#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace sacr {

struct Candidate {
    int frame_id;
    int64_t evidence_time;
    double low_ratio_loss;
    double high_ratio_loss;
};

inline double WorstRegret(const Candidate& candidate, double low_min, double high_min) {
    return std::max(candidate.low_ratio_loss - low_min,
                    candidate.high_ratio_loss - high_min);
}

// Each plane encodes one bit of up to 64 candidate scores. Indices refer to
// positions in the candidate block, so pinned frames are never encoded.
class RegretBitPlanes {
public:
    void Add(std::size_t position, double normalized_regret) {
        const auto code = static_cast<unsigned>(63.0 * normalized_regret);
        const auto position_bit = uint64_t{1} << position;
        active_ |= position_bit;
        for (unsigned bit = 0; bit < planes_.size(); ++bit) {
            if ((code & (1u << bit)) != 0) planes_[bit] |= position_bit;
        }
    }

    uint64_t MinimumBucket() const {
        uint64_t active = active_;
        for (std::size_t bit = planes_.size(); bit > 0; --bit) {
            const uint64_t zeroes = active & ~planes_[bit - 1];
            if (zeroes != 0) active = zeroes;
        }
        return active;
    }

private:
    std::array<uint64_t, 6> planes_{};
    uint64_t active_ = 0;
};

inline int SelectVictim(const std::vector<Candidate>& candidates, bool use_bit_planes) {
    double low_min = std::numeric_limits<double>::infinity();
    double high_min = std::numeric_limits<double>::infinity();
    for (const Candidate& candidate : candidates) {
        low_min = std::min(low_min, candidate.low_ratio_loss);
        high_min = std::min(high_min, candidate.high_ratio_loss);
    }

    double best_regret = std::numeric_limits<double>::infinity();
    int64_t oldest_evidence = std::numeric_limits<int64_t>::max();
    int best_frame = -1;
    auto consider = [&](const Candidate& candidate, double regret) {
        if (regret < best_regret ||
            (regret == best_regret && candidate.evidence_time < oldest_evidence)) {
            best_regret = regret;
            oldest_evidence = candidate.evidence_time;
            best_frame = candidate.frame_id;
        }
    };

    if (!use_bit_planes) {
        for (const Candidate& candidate : candidates) {
            consider(candidate, WorstRegret(candidate, low_min, high_min));
        }
        return best_frame;
    }

    constexpr std::size_t block_width = 64;
    for (std::size_t start = 0; start < candidates.size(); start += block_width) {
        const std::size_t count = std::min(block_width, candidates.size() - start);
        RegretBitPlanes planes;
        std::array<double, block_width> regrets;
        for (std::size_t slot = 0; slot < count; ++slot) {
            regrets[slot] = WorstRegret(candidates[start + slot], low_min, high_min);
            planes.Add(slot, std::clamp(regrets[slot], 0.0, 1.0));
        }
        // Quantization is monotone. The exact minimum must be in the lowest
        // nonempty bucket, whose members are scored with the scalar rule.
        const uint64_t finalists = planes.MinimumBucket();
        for (std::size_t slot = 0; slot < count; ++slot) {
            if ((finalists & (uint64_t{1} << slot)) != 0) {
                consider(candidates[start + slot], regrets[slot]);
            }
        }
    }
    return best_frame;
}

}  // namespace sacr
