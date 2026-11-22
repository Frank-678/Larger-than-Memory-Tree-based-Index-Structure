#include "disk_manager.h"
#include "buffer_pool.h"
#include "bplus_tree.h"
#include "test_helpers.h"
#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include <numeric>
#include <cmath>

// Measurement repeats for read-only benchmarks.
// Expensive large-scale benchmarks use fewer repeats.
static constexpr int REPEATS = 4;       // 1 warm-up + 3 steady-state
static constexpr int REPEATS_LARGE = 3; // 1 warm-up + 2 steady-state
#include <cstring>
#include <fstream>
#include <string>
#include <filesystem>
#include <algorithm>
#include <optional>
#include <array>

// ============================================================================
// Benchmark 1: Lookup throughput at different data scales
// ============================================================================
void Benchmark_Lookup_Performance() {
    std::cout << "\n>>> [Benchmark 1] Lookup throughput at various scales" << std::endl;
    std::ofstream out_file("data/lookup_iops_by_scale.csv");
    out_file << "Scale,Run,Lookup_IOPS\n";

    const std::vector<int> scales = {1000, 10000, 100000, 500000, 1000000};

    for (int scale : scales) {
        std::remove("ltm_lookup_test.db");
        DiskManager dm("ltm_lookup_test.db");
        BufferPool bp(64, &dm);
        BPlusTree tree(&bp);

        for (int i = 1; i <= scale; ++i) {
            tree.Insert(i, i * 10);
        }

        int repeats = (scale <= 100000) ? REPEATS : REPEATS_LARGE;
        std::mt19937 rng(42);
        std::uniform_int_distribution<int> dist(1, scale);
        std::vector<int> keys(scale);
        for (int i = 0; i < scale; ++i) keys[i] = dist(rng);

        // --- WARM-UP: prime cache before any timed run ---
        {
            ValueType val;
            for (int i = 0; i < scale; ++i) tree.GetValue(keys[i], &val);
        }

        for (int r = 0; r < repeats; ++r) {
            auto time_start = std::chrono::high_resolution_clock::now();
            int operations = 0;

            for (int i = 0; i < scale; ++i) {
                ValueType val;
                if (tree.GetValue(keys[i], &val)) {
                    operations++;
                }
            }

            auto time_end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
            double iops = (operations / time_ms) * 1000.0;

            out_file << scale << "," << r << "," << (int)iops << "\n";
        }

        // Print a one-line summary showing min and max across runs
        std::cout << "  Scale " << scale << ": (see CSV for all runs)" << std::endl;
    }
    out_file.close();
    std::cout << "[OK] Data written to data/lookup_iops_by_scale.csv" << std::endl;
}

// ============================================================================
// Benchmark 2: Cache pressure test
// Measures throughput as pool size varies with a fixed working set.
// Demonstrates the "throughput cliff": when the pool is large enough to hold
// the entire working set, IOPS jump dramatically because evictions stop.
// ============================================================================
void Benchmark_Cache_Pressure() {
    std::cout << "\n>>> [Benchmark 2] Cache pressure: throughput vs pool size" << std::endl;
    std::ofstream out_file("data/cache_pressure_by_pool_size.csv");
    out_file << "PoolSize,Run,Throughput_IOPS\n";

    const int working_set = 200;
    const std::vector<int> pool_sizes = {4, 8, 16, 32, 64, 128, 256};
    const int total_accesses = 50000;

    for (int pool_size : pool_sizes) {
        std::remove("ltm_cache_pressure.db");
        DiskManager dm("ltm_cache_pressure.db");
        BufferPool bp(pool_size, &dm);

        std::vector<page_id_t> pids(working_set);
        for (int i = 0; i < working_set; ++i) {
            Page* p = bp.NewPage(&pids[i]);
            if (p) {
                std::memset(p->GetData(), static_cast<char>(i), PAGE_SIZE);
                bp.UnpinPage(pids[i], true);
            }
        }

        // --- WARM-UP: prime cache ---
        {
            std::mt19937 rng_wu(static_cast<unsigned>(pool_size));
            std::uniform_int_distribution<int> dist_wu(0, working_set - 1);
            for (int i = 0; i < total_accesses / 10; ++i) {
                int idx = dist_wu(rng_wu);
                Page* p = bp.FetchPage(pids[idx]);
                if (p) bp.UnpinPage(pids[idx], false);
            }
        }

        for (int r = 0; r < REPEATS; ++r) {
            std::mt19937 rng(static_cast<unsigned>(pool_size * (r + 1)));
            std::uniform_int_distribution<int> dist(0, working_set - 1);

            auto time_start = std::chrono::high_resolution_clock::now();
            for (int i = 0; i < total_accesses; ++i) {
                int idx = dist(rng);
                Page* p = bp.FetchPage(pids[idx]);
                if (p) bp.UnpinPage(pids[idx], false);
            }
            auto time_end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
            double iops = (total_accesses / time_ms) * 1000.0;

            out_file << pool_size << "," << r << "," << (int)iops << "\n";
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/cache_pressure_by_pool_size.csv" << std::endl;
}

// ============================================================================
// Benchmark 3: B+ tree height evolution with data scale
// ============================================================================
void Benchmark_Tree_Height_Evolution() {
    std::cout << "\n>>> [Benchmark 3] Tree height evolution" << std::endl;
    std::ofstream out_file("data/tree_height_evolution.csv");
    out_file << "Scale,Tree_Height\n";

    const std::vector<int> scales = {100, 500, 1000, 5000, 10000, 50000, 100000, 500000, 1000000};

    for (int scale : scales) {
        std::remove("ltm_height_test.db");
        DiskManager dm("ltm_height_test.db");
        BufferPool bp(64, &dm);
        BPlusTree tree(&bp);

        for (int i = 1; i <= scale; ++i) {
            tree.Insert(i, i * 10);
        }

        int height = tree.GetHeight();
        out_file << scale << "," << height << "\n";
    }
    out_file.close();
    std::cout << "[OK] Data written to data/tree_height_evolution.csv" << std::endl;
}

// ============================================================================
// Benchmark 4: Sequential vs random access throughput
// ============================================================================
void Benchmark_Sequential_vs_Random() {
    std::cout << "\n>>> [Benchmark 4] Sequential vs random access" << std::endl;
    std::ofstream out_file("data/sequential_vs_random.csv");
    out_file << "DataSize,AccessPattern,Run,IOPS\n";

    const std::vector<int> data_sizes = {10000, 50000, 100000, 500000, 1000000};

    for (int size : data_sizes) {
        std::remove("ltm_seq_vs_rand.db");
        DiskManager dm("ltm_seq_vs_rand.db");
        BufferPool bp(32, &dm);
        BPlusTree tree(&bp);

        for (int i = 1; i <= size; ++i) {
            tree.Insert(i, i * 10);
        }

        int rpt = (size <= 100000) ? REPEATS : REPEATS_LARGE;

        // Prepare random key sequence (needed for both warm-up and timed runs)
        std::mt19937 rng(42);
        std::uniform_int_distribution<int> dist(1, size);
        std::vector<int> keys(size);
        for (int i = 0; i < size; ++i) keys[i] = dist(rng);

        // --- WARM-UP: prime cache for sequential ---
        { ValueType val; for (int i = 1; i <= size; ++i) tree.GetValue(i, &val); }

        // Sequential: rpt times
        for (int r = 0; r < rpt; ++r) {
            auto time_start = std::chrono::high_resolution_clock::now();
            int ops = 0;
            for (int i = 1; i <= size; ++i) {
                ValueType val;
                if (tree.GetValue(i, &val)) ops++;
            }
            auto time_end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
            out_file << size << ",seq," << r << "," << (int)((ops / time_ms) * 1000.0) << "\n";
        }

        // --- WARM-UP: prime cache for random ---
        { ValueType val; for (int i = 0; i < size; ++i) tree.GetValue(keys[i], &val); }

        // Random: rpt times

        for (int r = 0; r < rpt; ++r) {
            auto time_start = std::chrono::high_resolution_clock::now();
            int ops = 0;
            for (int i = 0; i < size; ++i) {
                ValueType val;
                if (tree.GetValue(keys[i], &val)) ops++;
            }
            auto time_end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
            out_file << size << ",rand," << r << "," << (int)((ops / time_ms) * 1000.0) << "\n";
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/sequential_vs_random.csv" << std::endl;
}

// ============================================================================
// Benchmark 5: Write amplification analysis
// ============================================================================
void Benchmark_Write_Amplification() {
    std::cout << "\n>>> [Benchmark 5] Write amplification factor" << std::endl;
    std::ofstream out_file("data/write_amplification.csv");
    out_file << "UpdateSize,WAF\n";

    const std::vector<int> update_sizes = {8, 64, 256, 1024, 2048};

    for (int size : update_sizes) {
        std::remove("ltm_waf_test.db");
        DiskManager dm("ltm_waf_test.db");
        BufferPool bp(4, &dm);

        std::vector<page_id_t> pids(10);
        for (int i = 0; i < 10; ++i) {
            Page* p = bp.NewPage(&pids[i]);
            if (p) bp.UnpinPage(pids[i], true);
        }

        int64_t logical_bytes = 0;
        int64_t physical_bytes = 0;

        for (int i = 0; i < 100; ++i) {
            page_id_t target_pid = pids[i % 10];
            Page* p = bp.FetchPage(target_pid);
            if (!p) continue;

            // Simulate logical update
            int offset = (i * 8) % (PAGE_SIZE - size);
            std::memset(p->GetData() + offset, 0xAA, size);
            logical_bytes += size;
            bp.UnpinPage(target_pid, true);

            // Force eviction: access a new page to push the dirty page out
            page_id_t dummy;
            Page* evict_p = bp.NewPage(&dummy);
            if (evict_p) bp.UnpinPage(dummy, false);
            physical_bytes += PAGE_SIZE; // Each eviction writes 4KB
        }

        double waf = static_cast<double>(physical_bytes) / logical_bytes;
        out_file << size << "," << waf << "\n";
        std::cout << "  Update=" << size << "B: WAF=" << waf << "x" << std::endl;
    }
    out_file.close();
    std::cout << "[OK] Data written to data/write_amplification.csv" << std::endl;
}

// ============================================================================
// Benchmark 6: Mixed workload (insert + lookup + update)
// ============================================================================
void Benchmark_Mixed_Workload() {
    std::cout << "\n>>> [Benchmark 6] Mixed workload (30% Insert + 50% Lookup + 20% Update)" << std::endl;
    std::ofstream out_file("data/mixed_workload.csv");
    out_file << "Scale,Mixed_IOPS\n";

    const std::vector<int> scales = {10000, 50000, 100000, 500000, 1000000};

    for (int scale : scales) {
        std::remove("ltm_mixed.db");
        DiskManager dm("ltm_mixed.db");
        BufferPool bp(64, &dm);
        BPlusTree tree(&bp);

        for (int i = 1; i <= scale / 2; ++i) {
            tree.Insert(i, i * 10);
        }

        auto time_start = std::chrono::high_resolution_clock::now();
        int operations = 0;

        std::mt19937 rng(777);
        std::uniform_int_distribution<int> dist(1, scale / 2);
        std::uniform_int_distribution<int> op_dist(0, 99);

        int inserts = 0, lookups = 0, updates = 0;
        for (int i = 0; i < scale; ++i) {
            int op = op_dist(rng);
            if (op < 30 && inserts < (int)(scale * 0.3)) {
                tree.Insert(scale / 2 + i + 1, (scale / 2 + i + 1) * 10);
                inserts++;
            } else if (op < 80 && lookups < (int)(scale * 0.5)) {
                ValueType val;
                tree.GetValue(dist(rng), &val);
                lookups++;
            } else if (updates < (int)(scale * 0.2)) {
                tree.Insert(dist(rng), dist(rng) * 10);
                updates++;
            }
            operations++;
        }

        auto time_end = std::chrono::high_resolution_clock::now();
        double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
        double iops = (operations / time_ms) * 1000.0;

        out_file << scale << "," << (int)iops << "\n";
        std::cout << "  Scale " << scale << ": " << (int)iops << " IOPS" << std::endl;
    }
    out_file.close();
    std::cout << "[OK] Data written to data/mixed_workload.csv" << std::endl;
}

// ============================================================================
// Benchmark 7: Working set vs pool size throughput
// Directly demonstrates LRU eviction cost: when working set exceeds pool,
// throughput drops significantly due to constant page reloading from disk.
// ============================================================================
void Benchmark_WorkingSet_Throughput() {
    std::cout << "\n>>> [Benchmark 7] Working set vs pool size: eviction impact on throughput" << std::endl;
    std::ofstream out_file("data/working_set_pressure.csv");
    out_file << "WorksetSize,PoolSize,Run,Throughput_IOPS\n";

    const int pool_size = 10;
    const std::vector<int> workset_sizes = {5, 10, 20, 50, 100, 500, 1000};
    const int total_accesses = 10000;

    for (int ws : workset_sizes) {
        std::remove("ltm_workset_test.db");
        DiskManager dm("ltm_workset_test.db");
        BufferPool bp(pool_size, &dm);

        std::vector<page_id_t> pids(ws);
        for (int i = 0; i < ws; ++i) {
            Page* p = bp.NewPage(&pids[i]);
            if (p) {
                std::memset(p->GetData(), static_cast<char>(i), PAGE_SIZE);
                bp.UnpinPage(pids[i], true);
            }
        }

        // --- WARM-UP: prime cache ---
        {
            for (int i = 0; i < total_accesses / 10; ++i) {
                int idx = i % ws;
                Page* p = bp.FetchPage(pids[idx]);
                if (p) bp.UnpinPage(pids[idx], false);
            }
        }

        for (int r = 0; r < REPEATS; ++r) {
            auto time_start = std::chrono::high_resolution_clock::now();
            for (int i = 0; i < total_accesses; ++i) {
                int idx = ((i % ws) + r) % ws; // slight offset per run for variety
                Page* p = bp.FetchPage(pids[idx]);
                if (p) bp.UnpinPage(pids[idx], false);
            }
            auto time_end = std::chrono::high_resolution_clock::now();
            double time_ms = std::chrono::duration<double, std::milli>(time_end - time_start).count();
            out_file << ws << "," << pool_size << "," << r << "," << (int)(total_accesses / time_ms * 1000.0) << "\n";
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/working_set_pressure.csv" << std::flush;
    std::cout << std::endl;
}

// ============================================================================
// Benchmark 8: Scan pollution resistance (LRU vs LRU-K)
// ============================================================================
void Benchmark_Scan_Pollution_LRU_vs_LRUK() {
    std::cout << "\n>>> [Benchmark 8] Scan pollution: LRU vs LRU-K" << std::endl;
    std::ofstream out_file("data/scan_pollution_lru_vs_lruk.csv");
    out_file << "Policy,Run,HotHitRate,Evictions,Throughput_IOPS\n";

    for (ReplacementPolicy policy : {ReplacementPolicy::LRU, ReplacementPolicy::LRU_K}) {
        for (int r = 0; r < 3; ++r) {
            std::remove("ltm_scan_pollution.db");
            DiskManager dm("ltm_scan_pollution.db");

            std::vector<page_id_t> hot(4), cold(512);
            char buf[PAGE_SIZE];
            for (page_id_t& id : hot) {
                id = dm.AllocatePage();
                std::memset(buf, 0x11, PAGE_SIZE);
                dm.WritePage(id, buf);
            }
            for (page_id_t& id : cold) {
                id = dm.AllocatePage();
                std::memset(buf, 0x22, PAGE_SIZE);
                dm.WritePage(id, buf);
            }

            BufferPool bp(16, &dm, policy, 2);

            // Establish the four hot pages as true K-hot residents.
            for (int i = 0; i < 64; ++i) {
                page_id_t hot_id = hot[i % hot.size()];
                Page* p = bp.FetchPage(hot_id, AccessKind::Regular);
                if (p) bp.UnpinPage(hot_id, false);
            }

            bp.ResetStats();
            auto start = std::chrono::high_resolution_clock::now();

            // Burst scan with no interleaved hot accesses. Plain LRU should evict
            // the hot pages; LRU-K scan hints should let one-time scan pages evict
            // one another before established hot pages.
            for (page_id_t scan_id : cold) {
                Page* s = bp.FetchPage(scan_id, AccessKind::Scan);
                if (s) bp.UnpinPage(scan_id, false);
            }

            int hot_hits = 0;
            for (page_id_t hot_id : hot) {
                BufferPoolStats before = bp.GetStats();
                Page* h = bp.FetchPage(hot_id, AccessKind::Regular);
                BufferPoolStats after = bp.GetStats();
                if (h) bp.UnpinPage(hot_id, false);
                if (after.hits > before.hits) hot_hits++;
            }

            auto end = std::chrono::high_resolution_clock::now();
            double ms = std::chrono::duration<double, std::milli>(end - start).count();
            BufferPoolStats stats = bp.GetStats();
            out_file << (policy == ReplacementPolicy::LRU ? "LRU" : "LRU-K") << ","
                     << r << "," << (static_cast<double>(hot_hits) / hot.size()) << ","
                     << stats.evictions << "," << static_cast<int>((cold.size() + hot.size()) / ms * 1000.0) << "\n";
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/scan_pollution_lru_vs_lruk.csv" << std::endl;
}

// ============================================================================
// Benchmark 9: Mini-page write buffer
// ============================================================================
void Benchmark_MiniPage_Write_Buffer() {
    std::cout << "\n>>> [Benchmark 9] Mini-page write buffer" << std::endl;
    std::ofstream out_file("data/mini_page_write_buffer.csv");
    out_file << "Mode,LogicalBytes,EstimatedPhysicalBytes,WAF,MiniFlushes\n";

    const int updates = 4096;
    const int update_size = 8;

    {
        std::remove("ltm_minipage_direct.db");
        DiskManager dm("ltm_minipage_direct.db");
        BufferPool bp(4, &dm);
        page_id_t pid;
        Page* p = bp.NewPage(&pid);
        if (p) bp.UnpinPage(pid, true);
        for (int i = 0; i < updates; ++i) {
            Page* page = bp.FetchPage(pid);
            if (page) {
                std::memset(page->GetData() + ((i * update_size) % (PAGE_SIZE - update_size)), 0xAB, update_size);
                bp.UnpinPage(pid, true);
            }
        }
        int64_t logical = static_cast<int64_t>(updates) * update_size;
        int64_t physical = static_cast<int64_t>(updates) * PAGE_SIZE;
        out_file << "Direct," << logical << "," << physical << "," << (static_cast<double>(physical) / logical) << ",0\n";
    }

    {
        std::remove("ltm_minipage_buffered.db");
        DiskManager dm("ltm_minipage_buffered.db");
        BufferPool bp(4, &dm);
        page_id_t pid;
        Page* p = bp.NewPage(&pid);
        if (p) bp.UnpinPage(pid, true);
        char bytes[update_size];
        std::memset(bytes, 0xCD, update_size);
        for (int i = 0; i < updates; ++i) {
            bp.MiniWrite(pid, (i * update_size) % (PAGE_SIZE - update_size), bytes, update_size);
        }
        bp.FlushAllMiniPages();
        BufferPoolStats stats = bp.GetStats();
        int64_t logical = static_cast<int64_t>(updates) * update_size;
        int64_t physical = stats.mini_flushes * PAGE_SIZE;
        out_file << "MiniPage," << logical << "," << physical << "," << (static_cast<double>(physical) / logical) << "," << stats.mini_flushes << "\n";
    }

    out_file.close();
    std::cout << "[OK] Data written to data/mini_page_write_buffer.csv" << std::endl;
}

// ============================================================================
// Research benchmark: Structure-Aware Cost Replacement (SACR)
//
// The trace deliberately mixes three signals that conventional recency sees
// only as undifferentiated page references:
//   1) repeated B+ tree path pages (root / internal / leaf),
//   2) one-pass leaf scans, and
//   3) dirty update leaves.
// We report logical page reads (misses), page writes caused by eviction, and
// their sum.  This is a buffer-level I/O metric, not a device-level claim.
// ============================================================================
namespace {
struct SACRVariant {
    const char* name;
    ReplacementPolicy policy;
    bool scan_hint;
    bool structure;
    bool write_cost;
    bool use_bit_planes = false;
};

struct WorkloadMix {
    const char* name;
    int point;
    int scan;
    int update;
    bool use_mini_writes = false;
};

void PreparePages(DiskManager& dm, std::vector<page_id_t>* ids, int count, char fill) {
    ids->resize(count);
    char page[PAGE_SIZE];
    std::memset(page, fill, PAGE_SIZE);
    for (page_id_t& id : *ids) {
        id = dm.AllocatePage();
        dm.WritePage(id, page);
    }
}

void RunSACRTrace(const SACRVariant& variant, const WorkloadMix& mix,
                  int run, double write_cost, std::ostream& out,
                  std::optional<double> decision_write_cost = std::nullopt) {
    std::remove("ltm_sacr.db");
    DiskManager dm("ltm_sacr.db");

    std::vector<page_id_t> internal, hot, update, scan;
    PreparePages(dm, &internal, 12, 0x10);
    PreparePages(dm, &hot, 8, 0x20);
    PreparePages(dm, &update, 16, 0x30);
    PreparePages(dm, &scan, 128, 0x40);

    BufferPool bp(24, &dm, variant.policy, 2);
    if (variant.policy == ReplacementPolicy::SACR) {
        bp.ConfigureSACR(variant.structure, variant.write_cost, 1.0,
                         decision_write_cost.value_or(write_cost));
    } else if (variant.policy == ReplacementPolicy::SACR_REGRET) {
        bp.ConfigureSACRRegret(0.25, 8.0, variant.use_bit_planes);
    }

    auto touch = [&](page_id_t id, AccessKind kind, PageRole role, int depth,
                     bool dirty) {
        Page* page = bp.FetchPage(id, kind, role, depth);
        if (!page) return;
        if (dirty) page->GetData()[0] = static_cast<char>(page->GetData()[0] + 1);
        bp.UnpinPage(id, dirty);
    };

    // Establish reusable path and leaf evidence before measurement.
    for (int i = 0; i < 96; ++i) {
        touch(internal[0], AccessKind::Regular, PageRole::Internal, 0, false);
        touch(internal[1 + (i % 11)], AccessKind::Regular, PageRole::Internal, 1, false);
        touch(hot[i % hot.size()], AccessKind::Regular, PageRole::Leaf, 2, false);
    }

    bp.ResetStats();
    const int logical_ops = 24000;
    int scan_cursor = run * 17;
    std::array<char, 256> update_bytes{};
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < logical_ops; ++i) {
        int selector = (i * 37 + run * 19) % 100;
        if (selector < mix.point) {
            // Skewed point reads: two leaves receive most requests.
            int leaf = ((i + run) % 10 < 7) ? ((i + run) & 1)
                                             : ((i * 5 + run) % hot.size());
            touch(internal[0], AccessKind::Regular, PageRole::Internal, 0, false);
            touch(internal[1 + ((i * 7 + run) % 11)], AccessKind::Regular, PageRole::Internal, 1, false);
            touch(hot[leaf], AccessKind::Regular, PageRole::Leaf, 2, false);
        } else if (selector < mix.point + mix.scan) {
            AccessKind kind = variant.scan_hint ? AccessKind::Scan : AccessKind::Regular;
            for (int j = 0; j < 4; ++j) {
                page_id_t id = scan[scan_cursor++ % scan.size()];
                touch(id, kind, PageRole::Leaf, 2, false);
            }
        } else {
            int leaf = (i * 11 + run * 3) % update.size();
            touch(internal[0], AccessKind::Update, PageRole::Internal, 0, false);
            touch(internal[1 + ((i * 5 + leaf) % 11)], AccessKind::Update, PageRole::Internal, 1, false);
            const bool buffer_write = mix.use_mini_writes && (i + run) % 3 != 0;
            touch(update[leaf], AccessKind::Update, PageRole::Leaf, 2, !buffer_write);
            if (buffer_write) {
                const int length = 32 << ((i + run) % 4);
                const int block = (i * 13 + run) % (PAGE_SIZE / length);
                update_bytes.fill(static_cast<char>(i % 127));
                bp.MiniWrite(update[leaf], block * length, update_bytes.data(), length);
            }
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    double elapsed_ms = std::chrono::duration<double, std::milli>(end - start).count();
    // Charge every policy for terminal dirty pages as well as eviction writes.
    // Otherwise a policy could appear to eliminate writes merely by postponing
    // them beyond the measurement window.
    bp.FlushAllPages();
    BufferPoolStats stats = bp.GetStats();
    double hit_rate = stats.fetches == 0 ? 0.0
        : static_cast<double>(stats.hits) / stats.fetches;
    int64_t total_io = stats.misses + stats.dirty_flushes;
    double weighted_cost = stats.misses + write_cost * stats.dirty_flushes;
    double throughput = stats.fetches / elapsed_ms * 1000.0;

    out << mix.name << ',' << variant.name << ',' << run << ','
        << write_cost << ',' << stats.fetches << ',' << stats.hits << ','
        << stats.misses << ',' << stats.dirty_flushes << ',' << total_io << ','
        << weighted_cost << ',' << hit_rate << ',' << static_cast<int64_t>(throughput) << '\n';
}
}  // namespace

void Benchmark_SACR_Ablation() {
    std::cout << "\n>>> [Research] SACR baseline and ablation" << std::endl;
    std::ofstream out_file("data/sacr_ablation.csv");
    out_file << "Workload,Policy,Run,WriteCost,Fetches,Hits,Misses,DirtyFlushes,TotalIO,WeightedIOCost,HitRate,Throughput_IOPS\n";

    const std::vector<SACRVariant> variants = {
        {"LRU", ReplacementPolicy::LRU, false, false, false},
        {"LRU-K", ReplacementPolicy::LRU_K, false, false, false},
        {"Semantic-LRU-K", ReplacementPolicy::LRU_K, true, false, false},
        {"SACR-R", ReplacementPolicy::SACR, true, false, false},
        {"SACR-RS", ReplacementPolicy::SACR, true, true, false},
        {"SACR-RSW", ReplacementPolicy::SACR, true, true, true},
    };
    const std::vector<WorkloadMix> mixes = {
        {"scan-heavy", 50, 35, 15},
        {"balanced", 50, 25, 25},
        {"update-heavy", 45, 10, 45},
    };

    for (const WorkloadMix& mix : mixes) {
        for (const SACRVariant& variant : variants) {
            for (int run = 0; run < 3; ++run) {
                // A common cost ratio is applied to every policy.  Baselines
                // ignore it during victim selection; SACR-RSW optimizes for it.
                RunSACRTrace(variant, mix, run, 4.0, out_file);
            }
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/sacr_ablation.csv" << std::endl;
}

void Benchmark_SACR_Cost_Sensitivity() {
    std::cout << "\n>>> [Research] SACR read/write cost sensitivity" << std::endl;
    std::ofstream out_file("data/sacr_cost_sensitivity.csv");
    out_file << "Workload,Policy,Run,WriteCost,Fetches,Hits,Misses,DirtyFlushes,TotalIO,WeightedIOCost,HitRate,Throughput_IOPS\n";

    const SACRVariant structure = {"SACR-RS", ReplacementPolicy::SACR, true, true, false};
    const SACRVariant full = {"SACR-RSW", ReplacementPolicy::SACR, true, true, true};
    const WorkloadMix update_heavy = {"update-heavy", 45, 10, 45};
    for (double write_cost : {0.25, 0.5, 1.0, 2.0, 4.0}) {
        for (int run = 0; run < 3; ++run) {
            RunSACRTrace(structure, update_heavy, run, write_cost, out_file);
            RunSACRTrace(full, update_heavy, run, write_cost, out_file);
        }
    }
    out_file.close();
    std::cout << "[OK] Data written to data/sacr_cost_sensitivity.csv" << std::endl;
}

void RunResearchBenchmarks() {
    std::filesystem::create_directories("data");
    Benchmark_SACR_Ablation();
    Benchmark_SACR_Cost_Sensitivity();
}

bool RunEncodingBenchmarks() {
    std::filesystem::create_directories("data");
    std::ofstream trace("data/sacr_regret_trace.csv");
    std::ofstream selection("data/sacr_regret_selection.csv");
    if (!trace || !selection) {
        std::cerr << "Cannot open SACR encoding benchmark outputs\n";
        return false;
    }
    trace << "Workload,Policy,Run,WriteCost,Fetches,Hits,Misses,DirtyFlushes,TotalIO,"
             "WeightedIOCost,HitRate,Throughput_IOPS\n";
    selection << "Candidates,Mode,Run,MeanDecisionNs,VictimChecksum\n";

    std::mt19937 generator(445);
    for (int count : {24, 64, 256, 1024}) {
        std::vector<std::vector<sacr::Candidate>> inputs(64);
        for (auto& candidates : inputs) {
            candidates.reserve(count);
            for (int i = 0; i < count; ++i) {
                const double read = (generator() % 10001) / 10000.0;
                const double write = static_cast<double>(generator() % 3);
                candidates.push_back({i, i, (read + 0.25 * write) / 1.5,
                                     (read + 8.0 * write) / 17.0});
            }
        }
        for (const auto& candidates : inputs) {
            if (sacr::SelectVictim(candidates, false) != sacr::SelectVictim(candidates, true)) {
                std::cerr << "Bit-plane selection disagreed with scalar selection\n";
                return false;
            }
        }
        for (int run = 0; run < 5; ++run) {
            for (int index = 0; index < 2; ++index) {
                const bool bits = (run + index) % 2 != 0;
                constexpr int repetitions = 128;
                int64_t checksum = 0;
                const auto start = std::chrono::steady_clock::now();
                for (int repeat = 0; repeat < repetitions; ++repeat) {
                    for (const auto& candidates : inputs) {
                        checksum += sacr::SelectVictim(candidates, bits);
                    }
                }
                const auto elapsed = std::chrono::steady_clock::now() - start;
                const double mean = std::chrono::duration<double, std::nano>(elapsed).count() /
                                    (repetitions * inputs.size());
                selection << count << ',' << (bits ? "BitPlanes" : "Scalar") << ','
                          << run << ',' << mean << ',' << checksum << '\n';
            }
        }
    }

    const WorkloadMix mixes[] = {{"scan-heavy", 50, 35, 15}, {"balanced", 50, 25, 25},
                                 {"update-heavy", 45, 10, 45},
                                 {"mini-write-heavy", 45, 10, 45, true}};
    struct Trial {
        SACRVariant variant;
        std::optional<double> decision_ratio;
    };
    const Trial trials[] = {
        {{"SACR-RS", ReplacementPolicy::SACR, true, true, false}, std::nullopt},
        {{"SACR-RSW-Matched", ReplacementPolicy::SACR, true, true, true}, std::nullopt},
        {{"SACR-RSW-Fixed1", ReplacementPolicy::SACR, true, true, true}, 1.0},
        {{"SACR-RSW-Fixed4", ReplacementPolicy::SACR, true, true, true}, 4.0},
        {{"SACR-Regret", ReplacementPolicy::SACR_REGRET, true, true, true}, std::nullopt},
        {{"SACR-Regret-Bits", ReplacementPolicy::SACR_REGRET, true, true, true, true}, std::nullopt},
    };
    for (const auto& mix : mixes) {
        for (double write_ratio : {0.25, 0.5, 1.0, 2.0, 4.0, 8.0}) {
            for (const Trial& trial : trials) {
                for (int run = 0; run < 3; ++run) {
                    RunSACRTrace(trial.variant, mix, run, write_ratio, trace, trial.decision_ratio);
                }
            }
        }
    }

    trace.close();
    selection.close();
    if (!trace || !selection) {
        std::cerr << "Failed to write SACR encoding benchmark outputs\n";
        return false;
    }
    std::cout << "Wrote data/sacr_regret_trace.csv and data/sacr_regret_selection.csv\n";
    return true;
}

// ============================================================================
// Run all benchmarks
// ============================================================================
void RunAllBenchmarks() {
    std::cout << "\n========== BENCHMARKS ==========" << std::endl;
    std::filesystem::create_directories("data");

    Benchmark_Lookup_Performance();
    Benchmark_Cache_Pressure();
    Benchmark_Tree_Height_Evolution();
    Benchmark_Sequential_vs_Random();
    Benchmark_Write_Amplification();
    Benchmark_Mixed_Workload();
    Benchmark_WorkingSet_Throughput();
    Benchmark_Scan_Pollution_LRU_vs_LRUK();
    Benchmark_MiniPage_Write_Buffer();
    Benchmark_SACR_Ablation();
    Benchmark_SACR_Cost_Sensitivity();

    std::cout << "\n========== All benchmarks complete ==========" << std::endl;
}
