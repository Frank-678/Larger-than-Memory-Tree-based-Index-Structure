#include "buffer_pool.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

// ============================================================================
// PageGuard — RAII pin lifetime guard.
// ============================================================================

PageGuard::PageGuard()
    : pool_(nullptr), page_(nullptr), page_id_(INVALID_PAGE_ID), dirty_(false) {}

PageGuard::PageGuard(BufferPool* pool, Page* page, page_id_t page_id)
    : pool_(pool), page_(page), page_id_(page_id), dirty_(false) {}

PageGuard::PageGuard(PageGuard&& other) noexcept
    : pool_(other.pool_), page_(other.page_), page_id_(other.page_id_), dirty_(other.dirty_) {
    other.pool_ = nullptr;
    other.page_ = nullptr;
    other.page_id_ = INVALID_PAGE_ID;
    other.dirty_ = false;
}

PageGuard& PageGuard::operator=(PageGuard&& other) noexcept {
    if (this != &other) {
        Drop();
        pool_ = other.pool_;
        page_ = other.page_;
        page_id_ = other.page_id_;
        dirty_ = other.dirty_;
        other.pool_ = nullptr;
        other.page_ = nullptr;
        other.page_id_ = INVALID_PAGE_ID;
        other.dirty_ = false;
    }
    return *this;
}

PageGuard::~PageGuard() { Drop(); }

Page* PageGuard::Get() { return page_; }
Page* PageGuard::operator->() { return page_; }
char* PageGuard::Data() { return page_ ? page_->GetData() : nullptr; }
bool PageGuard::IsValid() const { return page_ != nullptr; }
void PageGuard::MarkDirty() { dirty_ = true; }

void PageGuard::Drop() {
    if (pool_ && page_) {
        pool_->UnpinPage(page_id_, dirty_);
    }
    pool_ = nullptr;
    page_ = nullptr;
    page_id_ = INVALID_PAGE_ID;
    dirty_ = false;
}

// ============================================================================
// Intrusive doubly-linked-list helpers — O(1), zero heap allocation.
// All index arguments are frame_id_t values that also serve as indices
// into lru_nodes_[].  A node with prev == -1 && next == -1 is detached.
// ============================================================================

void BufferPool::DetachFromLRU(int frame_id) {
    int prev = lru_nodes_[frame_id].prev;
    int next = lru_nodes_[frame_id].next;

    if (prev != -1) lru_nodes_[prev].next = next;
    else            lru_head_ = next;  // was the head

    if (next != -1) lru_nodes_[next].prev = prev;
    else            lru_tail_ = prev;   // was the tail

    lru_nodes_[frame_id].prev = -1;
    lru_nodes_[frame_id].next = -1;
}

void BufferPool::AppendToLRU(int frame_id) {
    if (lru_nodes_[frame_id].prev != -1 || lru_nodes_[frame_id].next != -1 || lru_head_ == frame_id) {
        DetachFromLRU(frame_id);
    }

    if (lru_tail_ == -1) {
        lru_head_ = lru_tail_ = frame_id;
        lru_nodes_[frame_id].prev = -1;
        lru_nodes_[frame_id].next = -1;
    } else {
        lru_nodes_[lru_tail_].next = frame_id;
        lru_nodes_[frame_id].prev = lru_tail_;
        lru_nodes_[frame_id].next = -1;
        lru_tail_ = frame_id;
    }
}

int BufferPool::PopFromFree() {
    if (free_head_ == -1) return -1;

    int frame_id = free_head_;
    free_head_ = lru_nodes_[free_head_].next;

    if (free_head_ != -1) {
        lru_nodes_[free_head_].prev = -1;
    } else {
        free_tail_ = -1;
    }

    lru_nodes_[frame_id].prev = -1;
    lru_nodes_[frame_id].next = -1;
    return frame_id;
}

void BufferPool::PushToFree(int frame_id) {
    lru_nodes_[frame_id].prev = free_tail_;
    lru_nodes_[frame_id].next = -1;

    if (free_tail_ != -1) {
        lru_nodes_[free_tail_].next = frame_id;
    } else {
        free_head_ = frame_id;
    }
    free_tail_ = frame_id;
}

// ============================================================================
// Constructor / Destructor
// ============================================================================

BufferPool::BufferPool(size_t pool_size, DiskManager* disk_manager)
    : BufferPool(pool_size, disk_manager, ReplacementPolicy::LRU, 2) {}

BufferPool::BufferPool(size_t pool_size, DiskManager* disk_manager,
                       ReplacementPolicy policy, int lru_k)
    : pool_size_(pool_size), disk_manager_(disk_manager),
      free_head_(-1), free_tail_(-1),
      lru_head_(-1), lru_tail_(-1),
      policy_(policy), lru_k_(std::max(1, lru_k)) {

    if (policy_ == ReplacementPolicy::SACR_REGRET) regret_candidates_.reserve(pool_size_);
    pages_ = new Page[pool_size_];
    lru_nodes_ = new LRUNode[pool_size_];

    for (size_t i = 0; i < pool_size_; ++i) {
        lru_nodes_[i].prev = (i == 0) ? -1 : static_cast<int>(i - 1);
        lru_nodes_[i].next = (i == pool_size_ - 1) ? -1 : static_cast<int>(i + 1);
    }
    free_head_ = 0;
    free_tail_ = static_cast<int>(pool_size_ - 1);
}

BufferPool::~BufferPool() {
    FlushAllPages();
    delete[] pages_;
    delete[] lru_nodes_;
}

void BufferPool::FlushAllPages() {
    FlushAllMiniPages();
    for (size_t i = 0; i < pool_size_; ++i) {
        if (pages_[i].is_dirty_ && pages_[i].GetPageId() != INVALID_PAGE_ID) {
            disk_manager_->WritePage(pages_[i].GetPageId(), pages_[i].GetData());
            pages_[i].is_dirty_ = false;
            stats_.dirty_flushes++;
        }
    }
}

// ============================================================================
// Stats
// ============================================================================

BufferPoolStats BufferPool::GetStats() const { return stats_; }
void BufferPool::ResetStats() { stats_ = BufferPoolStats{}; }

// ============================================================================
// Replacement policy helpers
// ============================================================================

void BufferPool::RecordAccess(page_id_t page_id, AccessKind kind) {
    logical_time_++;
    if (kind == AccessKind::Scan) {
        return;
    }

    auto last = last_evidence_time_.find(page_id);
    if (last != last_evidence_time_.end()) {
        double interval = static_cast<double>(logical_time_ - last->second);
        evidence_interval_ewma_ = 0.875 * evidence_interval_ewma_ + 0.125 * interval;
    }
    last_evidence_time_[page_id] = logical_time_;

    auto& history = access_history_[page_id];
    history.push_back(logical_time_);
    while (static_cast<int>(history.size()) > lru_k_) {
        history.pop_front();
    }
}

int64_t BufferPool::BackwardKDistance(page_id_t page_id) const {
    auto it = access_history_.find(page_id);
    if (it == access_history_.end() || static_cast<int>(it->second.size()) < lru_k_) {
        return INT64_MAX;
    }
    return logical_time_ - it->second.front();
}

double BufferPool::ReuseEvidence(page_id_t page_id) const {
    int64_t distance = BackwardKDistance(page_id);
    if (distance == INT64_MAX) return 0.0;

    // The time scale is learned online from non-scan inter-arrival gaps.
    // This keeps the score dimensionless and avoids a workload-specific
    // fixed recency threshold.
    double tau = std::max(1.0, evidence_interval_ewma_);
    return tau / (tau + static_cast<double>(distance));
}

double BufferPool::StructuralPrior(page_id_t page_id) const {
    if (!sacr_use_structure_) return 0.0;
    auto it = page_semantics_.find(page_id);
    if (it == page_semantics_.end() || it->second.role != PageRole::Internal) {
        return 0.0;
    }
    int depth = std::max(0, it->second.depth);
    return 1.0 / static_cast<double>(depth + 1);
}

double BufferPool::WriteLoss(frame_id_t frame_id) const {
    if (!sacr_use_write_cost_) return 0.0;

    double loss = pages_[frame_id].is_dirty_ ? 1.0 : 0.0;
    page_id_t page_id = pages_[frame_id].GetPageId();
    auto it = mini_pages_.find(page_id);
    if (it != mini_pages_.end()) {
        double fill = std::min(1.0,
            static_cast<double>(it->second.buffered_bytes) / PAGE_SIZE);
        // A sparse pending buffer has more remaining coalescing opportunity.
        loss = std::max(loss, 1.0 + (1.0 - fill));
    }
    return loss;
}

double BufferPool::ReadLoss(page_id_t page_id) const {
    // Noisy-OR combines reuse history and structural coverage.
    return 1.0 - (1.0 - ReuseEvidence(page_id)) * (1.0 - 0.65 * StructuralPrior(page_id));
}

int64_t BufferPool::EvidenceTime(page_id_t page_id) const {
    const auto last = last_evidence_time_.find(page_id);
    return last == last_evidence_time_.end() ? 0 : last->second;
}

bool BufferPool::FindVictim(frame_id_t* out_frame_id) {
    int free_frame = PopFromFree();
    if (free_frame != -1) {
        *out_frame_id = static_cast<frame_id_t>(free_frame);
        return true;
    }

    if (policy_ == ReplacementPolicy::SACR) {
        return FindSACRVictim(out_frame_id);
    }
    if (policy_ == ReplacementPolicy::SACR_REGRET) {
        return FindSACRRegretVictim(out_frame_id);
    }
    if (policy_ == ReplacementPolicy::LRU_K) {
        return FindLRUKVictim(out_frame_id);
    }
    return FindLRUVictim(out_frame_id);
}

void BufferPool::ApplyMiniPageToFrame(frame_id_t frame_id) {
    page_id_t page_id = pages_[frame_id].GetPageId();
    auto it = mini_pages_.find(page_id);
    if (it == mini_pages_.end()) return;

    for (const MiniWriteRecord& record : it->second.records) {
        std::memcpy(pages_[frame_id].GetData() + record.offset,
                    record.bytes.data(), record.bytes.size());
    }
    pages_[frame_id].is_dirty_ = true;
    mini_pages_.erase(it);
    stats_.mini_flushes++;
}

bool BufferPool::FindLRUVictim(frame_id_t* out_frame_id) {
    for (int cur = lru_head_; cur != -1; cur = lru_nodes_[cur].next) {
        if (pages_[cur].pin_count_ == 0) {
            ApplyMiniPageToFrame(cur);
            if (pages_[cur].is_dirty_) {
                disk_manager_->WritePage(pages_[cur].GetPageId(), pages_[cur].GetData());
                stats_.dirty_flushes++;
            }
            page_table_.erase(pages_[cur].GetPageId());
            DetachFromLRU(cur);
            *out_frame_id = static_cast<frame_id_t>(cur);
            stats_.evictions++;
            return true;
        }
    }
    return false;
}

bool BufferPool::FindLRUKVictim(frame_id_t* out_frame_id) {
    int best_frame = -1;
    int64_t best_distance = -1;

    for (int cur = lru_head_; cur != -1; cur = lru_nodes_[cur].next) {
        if (pages_[cur].pin_count_ != 0) continue;

        page_id_t pid = pages_[cur].GetPageId();
        int64_t distance = BackwardKDistance(pid);
        if (distance == INT64_MAX) {
            best_frame = cur;
            break;
        }
        if (distance > best_distance) {
            best_distance = distance;
            best_frame = cur;
        }
    }

    if (best_frame == -1) return false;

    ApplyMiniPageToFrame(best_frame);
    if (pages_[best_frame].is_dirty_) {
        disk_manager_->WritePage(pages_[best_frame].GetPageId(), pages_[best_frame].GetData());
        stats_.dirty_flushes++;
    }
    page_table_.erase(pages_[best_frame].GetPageId());
    DetachFromLRU(best_frame);
    *out_frame_id = static_cast<frame_id_t>(best_frame);
    stats_.evictions++;
    return true;
}

bool BufferPool::FindSACRVictim(frame_id_t* out_frame_id) {
    int best_frame = -1;
    double best_loss = std::numeric_limits<double>::infinity();
    int64_t oldest_evidence = INT64_MAX;

    for (int cur = lru_head_; cur != -1; cur = lru_nodes_[cur].next) {
        if (pages_[cur].pin_count_ != 0) continue;

        page_id_t pid = pages_[cur].GetPageId();
        double loss = sacr_read_cost_ * ReadLoss(pid)
                    + sacr_write_cost_ * WriteLoss(cur);
        int64_t evidence_time = EvidenceTime(pid);

        if (loss < best_loss - 1e-12 ||
            (std::abs(loss - best_loss) <= 1e-12 && evidence_time < oldest_evidence)) {
            best_loss = loss;
            oldest_evidence = evidence_time;
            best_frame = cur;
        }
    }

    return EvictSACRFrame(best_frame, out_frame_id);
}

void BufferPool::ConfigureSACRRegret(double low_write_ratio, double high_write_ratio,
                                    bool use_bit_planes) {
    if (!std::isfinite(low_write_ratio) || !std::isfinite(high_write_ratio) ||
        low_write_ratio < 0.0 || high_write_ratio < low_write_ratio ||
        high_write_ratio > std::numeric_limits<double>::max() / 4.0) {
        throw std::invalid_argument("Expected a finite, non-negative SACR cost interval");
    }
    low_write_ratio_ = low_write_ratio;
    high_write_ratio_ = high_write_ratio;
    use_regret_bit_planes_ = use_bit_planes;
}

bool BufferPool::FindSACRRegretVictim(frame_id_t* out_frame_id) {
    regret_candidates_.clear();
    const double low_scale = 1.0 / (1.0 + 2.0 * low_write_ratio_);
    const double high_scale = 1.0 / (1.0 + 2.0 * high_write_ratio_);
    for (int cur = lru_head_; cur != -1; cur = lru_nodes_[cur].next) {
        if (pages_[cur].pin_count_ != 0) continue;
        const page_id_t pid = pages_[cur].GetPageId();
        const double read = ReadLoss(pid);
        const double write = WriteLoss(cur);
        // Each pairwise normalized loss difference is a monotone
        // linear-fractional function of the cost ratio. The maximum over
        // competitors and ratios is therefore attained at an endpoint.
        regret_candidates_.push_back({cur, EvidenceTime(pid),
                                      (read + low_write_ratio_ * write) * low_scale,
                                      (read + high_write_ratio_ * write) * high_scale});
    }
    return EvictSACRFrame(sacr::SelectVictim(regret_candidates_, use_regret_bit_planes_),
                          out_frame_id);
}

bool BufferPool::EvictSACRFrame(int frame_id, frame_id_t* out_frame_id) {
    if (frame_id == -1) return false;
    ApplyMiniPageToFrame(frame_id);
    if (pages_[frame_id].is_dirty_) {
        disk_manager_->WritePage(pages_[frame_id].GetPageId(), pages_[frame_id].GetData());
        stats_.dirty_flushes++;
    }
    page_table_.erase(pages_[frame_id].GetPageId());
    DetachFromLRU(frame_id);
    *out_frame_id = static_cast<frame_id_t>(frame_id);
    stats_.evictions++;
    return true;
}

// ============================================================================
// Fetch/New/Unpin
// ============================================================================

Page* BufferPool::FetchPage(page_id_t page_id) {
    return FetchPage(page_id, AccessKind::Regular);
}

Page* BufferPool::FetchPage(page_id_t page_id, AccessKind kind) {
    stats_.fetches++;

    auto it = page_table_.find(page_id);
    if (it != page_table_.end()) {
        stats_.hits++;
        frame_id_t frame_id = it->second;
        pages_[frame_id].pin_count_++;
        DetachFromLRU(frame_id);
        RecordAccess(page_id, kind);
        return &pages_[frame_id];
    }

    stats_.misses++;
    frame_id_t victim_frame;
    if (!FindVictim(&victim_frame)) return nullptr;

    Page* target_page = &pages_[victim_frame];
    target_page->ResetMemory();
    target_page->page_id_ = page_id;
    target_page->pin_count_ = 1;
    target_page->is_dirty_ = false;

    disk_manager_->ReadPage(page_id, target_page->GetData());
    page_table_[page_id] = victim_frame;
    RecordAccess(page_id, kind);
    return target_page;
}

Page* BufferPool::FetchPage(page_id_t page_id, AccessKind kind,
                            PageRole role, int depth) {
    Page* page = FetchPage(page_id, kind);
    if (page) SetPageContext(page_id, role, depth);
    return page;
}

void BufferPool::SetPageContext(page_id_t page_id, PageRole role, int depth) {
    page_semantics_[page_id] = PageSemanticState{role, depth};
}

void BufferPool::ConfigureSACR(bool use_structure, bool use_write_cost,
                               double read_cost, double write_cost) {
    sacr_use_structure_ = use_structure;
    sacr_use_write_cost_ = use_write_cost;
    sacr_read_cost_ = std::max(0.0, read_cost);
    sacr_write_cost_ = std::max(0.0, write_cost);
}

Page* BufferPool::NewPage(page_id_t* out_page_id) {
    frame_id_t frame_id;
    if (!FindVictim(&frame_id)) return nullptr;

    page_id_t new_page_id = disk_manager_->AllocatePage();
    *out_page_id = new_page_id;

    Page* target_page = &pages_[frame_id];
    target_page->ResetMemory();
    target_page->page_id_ = new_page_id;
    target_page->pin_count_ = 1;
    target_page->is_dirty_ = false;

    page_table_[new_page_id] = frame_id;
    RecordAccess(new_page_id, AccessKind::Regular);
    return target_page;
}

bool BufferPool::UnpinPage(page_id_t page_id, bool is_dirty) {
    auto it = page_table_.find(page_id);
    if (it == page_table_.end()) return false;

    frame_id_t frame_id = it->second;
    if (pages_[frame_id].pin_count_ <= 0) return false;

    pages_[frame_id].pin_count_--;
    if (is_dirty) pages_[frame_id].is_dirty_ = true;

    if (pages_[frame_id].pin_count_ == 0) {
        AppendToLRU(frame_id);
    }
    return true;
}

PageGuard BufferPool::FetchPageGuard(page_id_t page_id, AccessKind kind) {
    Page* page = FetchPage(page_id, kind);
    return PageGuard(this, page, page ? page_id : INVALID_PAGE_ID);
}

PageGuard BufferPool::NewPageGuard(page_id_t* out_page_id) {
    Page* page = NewPage(out_page_id);
    return PageGuard(this, page, page ? *out_page_id : INVALID_PAGE_ID);
}

// ============================================================================
// Mini-page write buffer — coalesces fragmented small writes before page flush.
// ============================================================================

bool BufferPool::MiniWrite(page_id_t page_id, int offset, const char* data, int size) {
    if (offset < 0 || size <= 0 || offset + size > PAGE_SIZE || data == nullptr) {
        return false;
    }

    MiniWriteRecord record;
    record.offset = offset;
    record.bytes.assign(data, data + size);

    MiniPageBuffer& buffer = mini_pages_[page_id];
    buffer.buffered_bytes += size;
    buffer.records.push_back(std::move(record));

    if (buffer.buffered_bytes >= MINI_PAGE_FLUSH_THRESHOLD) {
        return FlushMiniPage(page_id);
    }
    return true;
}

bool BufferPool::FlushMiniPage(page_id_t page_id) {
    auto it = mini_pages_.find(page_id);
    if (it == mini_pages_.end()) return true;

    MiniPageBuffer buffer = std::move(it->second);
    mini_pages_.erase(it);

    Page* page = FetchPage(page_id, AccessKind::Regular);
    if (!page) {
        mini_pages_[page_id] = std::move(buffer);
        return false;
    }

    for (const MiniWriteRecord& record : buffer.records) {
        std::memcpy(page->GetData() + record.offset, record.bytes.data(), record.bytes.size());
    }
    UnpinPage(page_id, true);
    stats_.mini_flushes++;
    return true;
}

void BufferPool::FlushAllMiniPages() {
    std::vector<page_id_t> ids;
    ids.reserve(mini_pages_.size());
    for (const auto& entry : mini_pages_) ids.push_back(entry.first);
    for (page_id_t id : ids) FlushMiniPage(id);
}
