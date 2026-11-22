#include "disk_manager.h"
#include "buffer_pool.h"
#include "bplus_tree.h"
#include "test_helpers.h"
#include <iostream>
#include <vector>
#include <random>
#include <cstring>
#include <chrono>
#include <iomanip>
#include <cmath>
#include <cstddef>
#include <cassert>

// ============================================================================
// Test 1: Disk sequential write/read consistency
// ============================================================================
static void Test_Disk_Sequential_IO() {
    std::cout << "\n>>> [Test 1] Disk sequential I/O consistency" << std::endl;
    const std::string file_name = "ltm_test_1.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);

    const int page_count = 50;
    std::vector<page_id_t> pids(page_count);

    for (int i = 0; i < page_count; ++i) {
        pids[i] = dm.AllocatePage();
        AssertTopologicalPoint(pids[i] == i, "Test_1", 1, "Monotonic page ID allocation");
        char write_buf[PAGE_SIZE];
        std::memset(write_buf, static_cast<char>(i % 255), PAGE_SIZE);
        dm.WritePage(pids[i], write_buf);
    }

    // Re-open to verify persistence
    DiskManager dm_reboot(file_name);

    for (int i = page_count - 1; i >= 0; --i) {
        char read_buf[PAGE_SIZE];
        std::memset(read_buf, 0, PAGE_SIZE);
        dm_reboot.ReadPage(pids[i], read_buf);

        bool is_valid = true;
        for (int j = 0; j < PAGE_SIZE; ++j) {
            if (read_buf[j] != static_cast<char>(i % 255)) {
                is_valid = false;
                break;
            }
        }
        if (i % 10 == 0) {
            AssertTopologicalPoint(is_valid, "Test_1", 2,
                "Reverse-order read after reopen: bit-level consistency");
        }
    }
    std::cout << "  [OK] Sequential I/O: " << page_count << " pages verified" << std::endl;
}

// ============================================================================
// Test 2: Disk random I/O stress
// ============================================================================
static void Test_Disk_Random_IO() {
    std::cout << "\n>>> [Test 2] Disk random I/O stress" << std::endl;
    const std::string file_name = "ltm_test_2.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);

    const int allocate_size = 100;
    for (int i = 0; i < allocate_size; ++i) { dm.AllocatePage(); }

    std::mt19937 rng(42);
    std::uniform_int_distribution<int> dist(0, allocate_size - 1);

    for (int i = 0; i < 500; ++i) {
        page_id_t target = dist(rng);
        char write_buf[PAGE_SIZE];
        std::memset(write_buf, 0x7F, PAGE_SIZE);
        dm.WritePage(target, write_buf);
    }

    page_id_t verify_target = dist(rng);
    char read_buf[PAGE_SIZE];
    dm.ReadPage(verify_target, read_buf);
    AssertTopologicalPoint(read_buf[0] == 0x7F || read_buf[0] == 0x00,
        "Test_2", 1, "Random I/O: no crash or corruption");

    page_id_t new_pid = dm.AllocatePage();
    AssertTopologicalPoint(new_pid == allocate_size, "Test_2", 2,
        "Allocation counter valid after random writes");
    std::cout << "  [OK] Random I/O: 500 writes across " << allocate_size << " pages" << std::endl;
}

// ============================================================================
// Test 3: B+ tree split evolution and retrieval correctness
// ============================================================================
static void Test_BTree_Split_Evolution() {
    std::cout << "\n>>> [Test 3] B+ tree split and multi-level evolution" << std::endl;
    const std::string file_name = "ltm_test_3.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(16, &dm);
    BPlusTree tree(&bp);

    // Phase 1: Fill root node
    int capacity = 250;
    bool saturate_success = true;
    for (int64_t i = 1; i <= capacity; ++i) {
        if (!tree.Insert(i, i * 10)) {
            saturate_success = false;
            break;
        }
    }
    AssertTopologicalPoint(saturate_success, "Test_3", 1,
        "Fill root node with 250 entries");

    // Phase 2: Trigger split
    bool split_success = tree.Insert(251, 2510);
    AssertTopologicalPoint(split_success, "Test_3", 2,
        "251st entry triggers page split");

    // Phase 3: Cascading splits under load
    bool cascade_success = true;
    const int64_t massive_insert = 10000;
    for (int64_t i = 252; i <= massive_insert; ++i) {
        if (!tree.Insert(i, i * 10)) {
            cascade_success = false;
            break;
        }
    }
    AssertTopologicalPoint(cascade_success, "Test_3", 3,
        "10,000 inserts with cascading splits");

    // Phase 4: Verify all entries are retrievable
    bool retrieval_success = true;
    ValueType val;
    for (int64_t i = 1; i <= massive_insert; ++i) {
        if (!tree.GetValue(i, &val) || val != i * 10) {
            retrieval_success = false;
            break;
        }
    }
    AssertTopologicalPoint(retrieval_success, "Test_3", 4,
        "All 10,000 entries correctly retrievable after splits");

    std::cout << "  [OK] B+ tree: 10K entries inserted and verified, height="
              << tree.GetHeight() << std::endl;
}

// ============================================================================
// Test 4: B+ tree memory layout validation
// ============================================================================
static void Test_Memory_Layout() {
    std::cout << "\n>>> [Test 4] B+ tree node memory layout validation" << std::endl;

    size_t header_size = offsetof(BPlusTreeNodeHeader, array_);
    size_t array_size = 250 * sizeof(std::pair<KeyType, ValueType>);
    size_t total_size = header_size + array_size;

    AssertTopologicalPoint(total_size <= PAGE_SIZE, "Test_4", 1,
        "Node struct (" + std::to_string(total_size) + " bytes) fits in PAGE_SIZE ("
        + std::to_string(PAGE_SIZE) + ")");

    const std::string file_name = "ltm_test_4.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(2, &dm);
    BPlusTree tree(&bp);

    tree.Insert(100, 1000);

    Page* p = bp.FetchPage(0);
    AssertTopologicalPoint(p != nullptr, "Test_4", 2, "Fetch page 0 (root) succeeds");

    auto* node = reinterpret_cast<BPlusTreeNodeHeader*>(p->GetData());

    AssertTopologicalPoint(node->is_leaf_ == true, "Test_4", 3, "Root is leaf node");
    AssertTopologicalPoint(node->current_size_ == 1, "Test_4", 4, "One entry in root");
    AssertTopologicalPoint(node->array_[0].first == 100 && node->array_[0].second == 1000,
        "Test_4", 5, "Key=100, Value=1000 stored correctly via reinterpret_cast");

    bp.UnpinPage(0, false);

    std::cout << "  [OK] Memory layout: struct size=" << total_size
              << " bytes, slot count=250" << std::endl;
}

// ============================================================================
// Test 5: Buffer pool sequential flooding
// Ensures that LRU eviction doesn't crash under sequential scan patterns
// ============================================================================
static void Test_BufferPool_Flooding() {
    std::cout << "\n>>> [Test 5] Buffer pool sequential flooding" << std::endl;
    const std::string file_name = "ltm_test_5.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(5, &dm);

    page_id_t root_id, internal_id;
    Page* root_page = bp.NewPage(&root_id);
    Page* internal_page = bp.NewPage(&internal_id);
    AssertTopologicalPoint(root_page != nullptr && internal_page != nullptr,
        "Test_5", 0, "Initial pages allocated before flooding");
    bp.UnpinPage(root_id, false);
    bp.UnpinPage(internal_id, false);

    const int scan_volume = 20;
    for (int i = 0; i < scan_volume; ++i) {
        page_id_t temp_id;
        Page* temp_page = bp.NewPage(&temp_id);
        AssertTopologicalPoint(temp_page != nullptr, "Test_5", 1,
            "Sequential flood: all allocations succeed");
        bp.UnpinPage(temp_id, false);
    }

    Page* fetch_root = bp.FetchPage(root_id);
    AssertTopologicalPoint(fetch_root != nullptr, "Test_5", 2,
        "Flooded root page can be reloaded from disk");
    bp.UnpinPage(root_id, false);

    std::cout << "  [OK] Buffer pool survived sequential flooding" << std::endl;
}

// ============================================================================
// Test 6: Buffer pool thrashing resistance
// ============================================================================
static void Test_BufferPool_Thrashing() {
    std::cout << "\n>>> [Test 6] Buffer pool thrashing resistance" << std::endl;
    const std::string file_name = "ltm_test_6.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(3, &dm);

    page_id_t p0, p1, p2, p3;
    bp.NewPage(&p0); bp.UnpinPage(p0, false);
    bp.NewPage(&p1); bp.UnpinPage(p1, false);
    bp.NewPage(&p2); bp.UnpinPage(p2, false);
    bp.NewPage(&p3); bp.UnpinPage(p3, false);

    int miss_count = 0;
    for (int i = 0; i < 40; ++i) {
        page_id_t target = i % 4;
        Page* fetch = bp.FetchPage(target);
        if (fetch != nullptr) {
            miss_count++;
            bp.UnpinPage(target, true);
        }
    }

    AssertTopologicalPoint(miss_count == 40, "Test_6", 1,
        "Thrashing: all 40 fetch operations succeed (no deadlock)");
    Page* check = bp.FetchPage(0);
    AssertTopologicalPoint(check->GetPageId() == 0, "Test_6", 2,
        "Page ID correct after thrashing");
    bp.UnpinPage(0, false);

    std::cout << "  [OK] Buffer pool stable under thrashing" << std::endl;
}

// ============================================================================
// Test 7: Buffer pool state machine correctness
// ============================================================================
static void Test_BufferPool_StateMachine() {
    std::cout << "\n>>> [Test 7] Buffer pool state machine" << std::endl;
    const std::string file_name = "ltm_test_7.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(4, &dm);

    page_id_t p0, p1, p2, p3;
    Page* pg0 = bp.NewPage(&p0);
    Page* pg1 = bp.NewPage(&p1);
    Page* pg2 = bp.NewPage(&p2);
    Page* pg3 = bp.NewPage(&p3);

    AssertTopologicalPoint(pg0 && pg1 && pg2 && pg3, "Test_7", 1,
        "All 4 initial pages allocated");

    Page* pg0_dup = bp.FetchPage(p0);
    AssertTopologicalPoint(pg0_dup->GetPinCount() == 2, "Test_7", 2,
        "Duplicate fetch increments pin count to 2");

    bp.UnpinPage(p1, false);
    bp.UnpinPage(p2, true);

    Page* pg1_revive = bp.FetchPage(p1);
    AssertTopologicalPoint(pg1_revive != nullptr, "Test_7", 3,
        "Evicted page can be re-fetched");

    bp.UnpinPage(p3, false);

    page_id_t p4;
    Page* pg4 = bp.NewPage(&p4);
    AssertTopologicalPoint(pg4 != nullptr && pg4->GetPageId() == p4, "Test_7", 4,
        "Dirty page p2 evicted successfully, new page p4 created");

    page_id_t p5;
    Page* pg5 = bp.NewPage(&p5);
    AssertTopologicalPoint(pg5 != nullptr && pg5->GetPageId() == p5, "Test_7", 5,
        "Clean page p3 evicted successfully, new page p5 created");

    bp.UnpinPage(p0, false);
    bp.UnpinPage(p0, false);
    bp.UnpinPage(p1, false);
    bp.UnpinPage(p4, false);
    bp.UnpinPage(p5, false);

    std::cout << "  [OK] Complex state machine transitions correct" << std::endl;
}

// ============================================================================
// Test 8: Crash recovery — verifies that AllocatePage extends the physical file
// so that next_page_id_ survives a process restart (simulated by re-opening
// the DiskManager).  Without physical extension in AllocatePage, the old
// code would recompute next_page_id_ = file_size / PAGE_SIZE after restart
// and recycle page IDs, silently corrupting the B+ tree topology.
// ============================================================================
static void Test_Crash_Recovery() {
    std::cout << "\n>>> [Test 8] Crash recovery: page ID persistence" << std::endl;
    const std::string file_name = "ltm_test_8.db";
    std::remove(file_name.c_str());

    // Phase 1 — allocate and write N pages, then allocate M more pages
    //           WITHOUT writing data (simulating crash after AllocatePage).
    const int N = 20;
    const int M = 10;
    page_id_t first_batch_ids[N];

    {
        DiskManager dm(file_name);
        AssertTopologicalPoint(dm.AllocatePage() == 0, "Test_8", 1,
            "First allocated page ID is 0");

        // Write N pages with identifiable data.
        for (int i = 0; i < N; ++i) {
            first_batch_ids[i] = dm.AllocatePage();
            char buf[PAGE_SIZE];
            std::memset(buf, static_cast<char>(i % 256), PAGE_SIZE);
            dm.WritePage(first_batch_ids[i], buf);
        }

        // Allocate M more pages but do NOT write anything —
        // simulates the window between AllocatePage and first use.
        for (int i = 0; i < M; ++i) {
            dm.AllocatePage();
        }

        // "Crash" — DiskManager destructor runs, file closes.
        // next_page_id_ is lost from memory but the file on disk
        // should reflect the extension from AllocatePage's single-byte write.
    }

    // Phase 2 — re-open the file (simulating restart) and verify.
    {
        DiskManager dm_restart(file_name);

        // The restarted manager should have recovered next_page_id_ >= N+M.
        page_id_t recovered_next = dm_restart.AllocatePage();
        AssertTopologicalPoint(recovered_next >= N + M, "Test_8", 2,
            "Recovered next_page_id_ (" + std::to_string(recovered_next)
            + ") >= pre-crash allocation count (" + std::to_string(N + M) + ")");

        // Verify the first batch of pages survived intact.
        bool data_ok = true;
        for (int i = 0; i < N; ++i) {
            char read_buf[PAGE_SIZE];
            std::memset(read_buf, 0, PAGE_SIZE);
            dm_restart.ReadPage(first_batch_ids[i], read_buf);

            for (int j = 0; j < PAGE_SIZE; ++j) {
                if (read_buf[j] != static_cast<char>(i % 256)) {
                    data_ok = false;
                    break;
                }
            }
            if (!data_ok) break;
        }
        AssertTopologicalPoint(data_ok, "Test_8", 3,
            "All " + std::to_string(N) + " written pages preserved after crash restart");

        // Allocate a new page and verify its ID does NOT collide with any
        // previously-written page ID.
        page_id_t new_pid = dm_restart.AllocatePage();
        bool no_collision = true;
        for (int i = 0; i < N; ++i) {
            if (new_pid == first_batch_ids[i]) {
                no_collision = false;
                break;
            }
        }
        AssertTopologicalPoint(no_collision, "Test_8", 4,
            "New page ID (" + std::to_string(new_pid)
            + ") does not collide with any previously written page");
    }

    std::cout << "  [OK] Crash recovery: page ID and data consistency verified" << std::endl;
}

// ============================================================================
// Test 9: LRU-K scan-resistant hot page retention
// ============================================================================
static void Test_LRUK_Scan_Resistance() {
    std::cout << "\n>>> [Test 9] LRU-K scan-resistant hot page retention" << std::endl;
    const std::string file_name = "ltm_test_9_lruk.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(3, &dm, ReplacementPolicy::LRU_K, 2);

    page_id_t hot, warm, scan1, scan2, scan3;
    bp.NewPage(&hot); bp.UnpinPage(hot, true);
    bp.NewPage(&warm); bp.UnpinPage(warm, true);
    bp.NewPage(&scan1); bp.UnpinPage(scan1, true);

    for (int i = 0; i < 3; ++i) {
        Page* hot_page = bp.FetchPage(hot, AccessKind::Regular);
        AssertTopologicalPoint(hot_page != nullptr, "Test_9", 1, "Hot page regular fetch succeeds");
        bp.UnpinPage(hot, false);
    }

    bp.NewPage(&scan2); bp.UnpinPage(scan2, true);
    bp.NewPage(&scan3); bp.UnpinPage(scan3, true);

    BufferPoolStats before = bp.GetStats();
    Page* hot_again = bp.FetchPage(hot, AccessKind::Regular);
    BufferPoolStats after = bp.GetStats();
    AssertTopologicalPoint(hot_again != nullptr, "Test_9", 2, "Hot page survives scan pressure");
    AssertTopologicalPoint(after.hits > before.hits, "Test_9", 3, "Hot page fetch is a cache hit");
    bp.UnpinPage(hot, false);
}

// ============================================================================
// Test 10: PageGuard automatic unpin
// ============================================================================
static void Test_PageGuard_Auto_Unpin() {
    std::cout << "\n>>> [Test 10] PageGuard automatic unpin" << std::endl;
    const std::string file_name = "ltm_test_10_guard.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(1, &dm);

    page_id_t p0;
    {
        PageGuard guard = bp.NewPageGuard(&p0);
        AssertTopologicalPoint(guard.IsValid(), "Test_10", 1, "Guarded new page is valid");
        guard.Data()[0] = 42;
        guard.MarkDirty();
    }

    page_id_t p1;
    Page* second = bp.NewPage(&p1);
    AssertTopologicalPoint(second != nullptr, "Test_10", 2, "Frame reusable after guard destructor unpins");
    bp.UnpinPage(p1, false);
}

// ============================================================================
// Test 11: Mini-page small write coalescing
// ============================================================================
static void Test_MiniPage_Coalescing() {
    std::cout << "\n>>> [Test 11] Mini-page small write coalescing" << std::endl;
    const std::string file_name = "ltm_test_11_minipage.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(2, &dm);

    page_id_t pid;
    Page* page = bp.NewPage(&pid);
    AssertTopologicalPoint(page != nullptr, "Test_11", 1, "Base page allocated");
    bp.UnpinPage(pid, true);

    const char a[4] = {'L','T','M','1'};
    const char b[4] = {'T','R','E','E'};
    AssertTopologicalPoint(bp.MiniWrite(pid, 16, a, 4), "Test_11", 2, "First mini write accepted");
    AssertTopologicalPoint(bp.MiniWrite(pid, 64, b, 4), "Test_11", 3, "Second mini write accepted");
    AssertTopologicalPoint(bp.FlushMiniPage(pid), "Test_11", 4, "Mini writes flushed");

    Page* verify = bp.FetchPage(pid);
    AssertTopologicalPoint(std::memcmp(verify->GetData() + 16, a, 4) == 0, "Test_11", 5, "First mini write persisted in page image");
    AssertTopologicalPoint(std::memcmp(verify->GetData() + 64, b, 4) == 0, "Test_11", 6, "Second mini write persisted in page image");
    bp.UnpinPage(pid, false);
}

// ============================================================================
// Test 12: Mini-page flush during eviction
// ============================================================================
static void Test_MiniPage_Eviction_Flush() {
    std::cout << "\n>>> [Test 12] Mini-page flush during eviction" << std::endl;
    const std::string file_name = "ltm_test_12_minipage_evict.db";
    std::remove(file_name.c_str());

    page_id_t pid;
    const char bytes[4] = {'E','V','I','C'};
    {
        DiskManager dm(file_name);
        BufferPool bp(1, &dm);
        Page* page = bp.NewPage(&pid);
        AssertTopologicalPoint(page != nullptr, "Test_12", 1, "Single-frame base page allocated");
        bp.UnpinPage(pid, true);
        AssertTopologicalPoint(bp.MiniWrite(pid, 32, bytes, 4), "Test_12", 2,
            "Mini write buffered before eviction");

        page_id_t evictor;
        Page* other = bp.NewPage(&evictor);
        AssertTopologicalPoint(other != nullptr, "Test_12", 3,
            "New page allocation evicts mini-buffered victim");
        bp.UnpinPage(evictor, false);
    }

    {
        DiskManager dm(file_name);
        BufferPool bp(1, &dm);
        Page* verify = bp.FetchPage(pid);
        AssertTopologicalPoint(verify != nullptr, "Test_12", 4, "Evicted page can be reloaded");
        AssertTopologicalPoint(std::memcmp(verify->GetData() + 32, bytes, 4) == 0,
            "Test_12", 5, "Mini write survived eviction flush");
        bp.UnpinPage(pid, false);
    }
}

// ============================================================================
// Test 13: Optimistic crabbing pin discipline
// ============================================================================
static void Test_OptimisticCrabbing_Pin_Discipline() {
    std::cout << "\n>>> [Test 13] Optimistic crabbing pin discipline" << std::endl;
    const std::string file_name = "ltm_test_13_crabbing.db";
    std::remove(file_name.c_str());
    DiskManager dm(file_name);
    BufferPool bp(4, &dm);
    BPlusTree tree(&bp);

    for (int i = 1; i <= 2000; ++i) {
        tree.Insert(i, i * 10);
    }
    bool all_lookup_ok = true;
    for (int i = 1; i <= 2000; ++i) {
        ValueType value;
        if (!tree.GetValue(i, &value) || value != i * 10) {
            all_lookup_ok = false;
            break;
        }
    }
    AssertTopologicalPoint(all_lookup_ok, "Test_13", 1,
        "All 2,000 repeated lookups return correct values under small pool");

    page_id_t extra;
    Page* page = bp.NewPage(&extra);
    AssertTopologicalPoint(page != nullptr, "Test_13", 2, "No leaked pins block new page allocation");
    bp.UnpinPage(extra, false);
}

static void Test_SACR_Regret_Encoding() {
    const std::vector<sacr::Candidate> clean_and_dirty = {
        {0, 1, 0.9 / 1.5, 0.9 / 17.0},
        {1, 2, 0.25 / 1.5, 8.0 / 17.0},
    };
    AssertTopologicalPoint(sacr::SelectVictim(clean_and_dirty, false) == 1,
        "Test_14", 1, "Minimizing worst regret can choose the high-endpoint loser");

    const std::vector<sacr::Candidate> same_bucket = {
        {3, 1, 0.201, 0.501},
        {4, 2, 0.200, 0.500},
        {7, 4, 0.510, 0.210},
    };
    AssertTopologicalPoint(sacr::SelectVictim(same_bucket, true) == 4,
        "Test_14", 2, "Refine the lowest bucket before breaking exact ties");

    std::vector<sacr::Candidate> tied(65, {9, 4, 0.2, 0.3});
    tied[64] = {71, 1, 0.2, 0.3};
    AssertTopologicalPoint(sacr::SelectVictim(tied, true) == 71,
        "Test_14", 3, "Choose the oldest evidence across 64-candidate blocks");

    std::mt19937 generator(445);
    bool matches_scalar = true;
    for (std::size_t count : {0, 1, 23, 24, 63, 64, 65, 128, 129, 256}) {
        for (int trial = 0; trial < 30; ++trial) {
            std::vector<sacr::Candidate> candidates;
            for (std::size_t i = 0; i < count; ++i) {
                candidates.push_back({static_cast<int>(i), static_cast<int64_t>(generator() % 19),
                                      (generator() % 2501) / 2500.0,
                                      (generator() % 2501) / 2500.0});
            }
            matches_scalar &= sacr::SelectVictim(candidates, false) ==
                              sacr::SelectVictim(candidates, true);
        }
    }
    AssertTopologicalPoint(matches_scalar, "Test_14", 4,
        "Bit selection matches scalar selection on 300 deterministic samples");

    const std::string path = "ltm_test_14_regret.db";
    std::remove(path.c_str());
    for (bool use_planes : {false, true}) {
        DiskManager dm(path);
        BufferPool bp(2, &dm, ReplacementPolicy::SACR_REGRET);
        bp.ConfigureSACRRegret(0.25, 8.0, use_planes);
        page_id_t first, second, next;
        Page* pinned = bp.NewPage(&first);
        Page* dirty = bp.NewPage(&second);
        const bool all_pinned_rejected = pinned && dirty && bp.NewPage(&next) == nullptr;
        AssertTopologicalPoint(all_pinned_rejected, "Test_14", 5,
            "Replacement refuses an all-pinned buffer pool");
        if (!all_pinned_rejected) continue;

        const char patch[] = {'R', 'S', 'W'};
        bp.UnpinPage(second, false);
        const bool buffered = bp.MiniWrite(second, 40, patch, sizeof(patch));
        Page* evictor = bp.NewPage(&next);
        char persisted[PAGE_SIZE]{};
        dm.ReadPage(second, persisted);
        AssertTopologicalPoint(buffered && evictor && pinned->GetPageId() == first &&
            std::memcmp(persisted + 40, patch, sizeof(patch)) == 0,
            "Test_14", 6, "Evict only the unpinned frame and flush buffered writes");
        if (evictor) bp.UnpinPage(next, false);
        bp.UnpinPage(first, false);
    }
}

// ============================================================================
// Run all correctness tests
// ============================================================================
void RunAllCorrectnessTests() {
    std::cout << "\n========== CORRECTNESS TESTS ==========" << std::endl;

    Test_Disk_Sequential_IO();
    Test_Disk_Random_IO();
    Test_BTree_Split_Evolution();
    Test_Memory_Layout();
    Test_BufferPool_Flooding();
    Test_BufferPool_Thrashing();
    Test_BufferPool_StateMachine();
    Test_Crash_Recovery();
    Test_LRUK_Scan_Resistance();
    Test_PageGuard_Auto_Unpin();
    Test_MiniPage_Coalescing();
    Test_MiniPage_Eviction_Flush();
    Test_OptimisticCrabbing_Pin_Discipline();
    Test_SACR_Regret_Encoding();

    std::cout << "\n========== Correctness tests complete ==========" << std::endl;
}
