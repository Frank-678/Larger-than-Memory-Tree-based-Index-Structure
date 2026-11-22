#pragma once
#include "common.h"
#include "page.h"
#include "disk_manager.h"
#include "sacr_regret.h"
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

// Intrusive doubly-linked list node for LRU/free lists.
// Indexed by frame_id_t (0..pool_size_-1), so frame_id IS the array index
// into lru_nodes_[]. This eliminates O(N) std::list::remove scans and avoids
// heap allocation per LRU operation.
struct LRUNode {
    int prev;  // previous node index (-1 = none)
    int next;  // next node index (-1 = none)
};

enum class ReplacementPolicy {
    LRU,
    LRU_K,
    SACR,
    SACR_REGRET
};

enum class AccessKind {
    Regular,
    Scan,
    Update
};

enum class PageRole {
    Unknown,
    Internal,
    Leaf
};

// Structure-Aware Cost Replacement (SACR) uses page semantics as evidence,
// not as hard pinning rules.  The index can publish a page's role and depth;
// the buffer manager combines that prior with reuse history and write cost.
struct PageSemanticState {
    PageRole role = PageRole::Unknown;
    int depth = -1;
};

struct BufferPoolStats {
    int64_t fetches = 0;
    int64_t hits = 0;
    int64_t misses = 0;
    int64_t evictions = 0;
    int64_t dirty_flushes = 0;
    int64_t mini_flushes = 0;
};

struct MiniWriteRecord {
    int offset = 0;
    std::vector<char> bytes;
};

struct MiniPageBuffer {
    std::vector<MiniWriteRecord> records;
    int buffered_bytes = 0;
};

class BufferPool;

class PageGuard {
public:
    PageGuard();
    PageGuard(BufferPool* pool, Page* page, page_id_t page_id);
    PageGuard(const PageGuard&) = delete;
    PageGuard& operator=(const PageGuard&) = delete;
    PageGuard(PageGuard&& other) noexcept;
    PageGuard& operator=(PageGuard&& other) noexcept;
    ~PageGuard();

    Page* Get();
    Page* operator->();
    char* Data();
    bool IsValid() const;
    void MarkDirty();
    void Drop();

private:
    BufferPool* pool_;
    Page* page_;
    page_id_t page_id_;
    bool dirty_;
};

class BufferPool {
public:
    BufferPool(size_t pool_size, DiskManager* disk_manager);
    BufferPool(size_t pool_size, DiskManager* disk_manager,
               ReplacementPolicy policy, int lru_k = 2);
    ~BufferPool();

    Page* FetchPage(page_id_t page_id);
    Page* FetchPage(page_id_t page_id, AccessKind kind);
    Page* FetchPage(page_id_t page_id, AccessKind kind,
                    PageRole role, int depth);
    Page* NewPage(page_id_t* out_page_id);
    bool UnpinPage(page_id_t page_id, bool is_dirty);

    void SetPageContext(page_id_t page_id, PageRole role, int depth);
    void ConfigureSACR(bool use_structure, bool use_write_cost,
                       double read_cost = 1.0, double write_cost = 1.0);
    void ConfigureSACRRegret(double low_write_ratio, double high_write_ratio,
                             bool use_bit_planes);

    PageGuard FetchPageGuard(page_id_t page_id, AccessKind kind = AccessKind::Regular);
    PageGuard NewPageGuard(page_id_t* out_page_id);

    bool MiniWrite(page_id_t page_id, int offset, const char* data, int size);
    bool FlushMiniPage(page_id_t page_id);
    void FlushAllMiniPages();
    void FlushAllPages();

    BufferPoolStats GetStats() const;
    void ResetStats();

private:
    bool FindVictim(frame_id_t* out_frame_id);
    bool FindLRUVictim(frame_id_t* out_frame_id);
    bool FindLRUKVictim(frame_id_t* out_frame_id);
    bool FindSACRVictim(frame_id_t* out_frame_id);
    bool FindSACRRegretVictim(frame_id_t* out_frame_id);
    bool EvictSACRFrame(int frame_id, frame_id_t* out_frame_id);
    void RecordAccess(page_id_t page_id, AccessKind kind);
    int64_t BackwardKDistance(page_id_t page_id) const;
    double ReuseEvidence(page_id_t page_id) const;
    double StructuralPrior(page_id_t page_id) const;
    double ReadLoss(page_id_t page_id) const;
    int64_t EvidenceTime(page_id_t page_id) const;
    double WriteLoss(frame_id_t frame_id) const;
    void ApplyMiniPageToFrame(frame_id_t frame_id);

    // Intrusive linked-list helpers — all O(1), zero heap allocation.
    void DetachFromLRU(int frame_id);
    void AppendToLRU(int frame_id);
    int  PopFromFree();
    void PushToFree(int frame_id);

    size_t pool_size_;
    DiskManager* disk_manager_;
    Page* pages_;  // heap-allocated page frames[pool_size_]

    std::unordered_map<page_id_t, frame_id_t> page_table_;  // page_id -> frame_id

    LRUNode* lru_nodes_;  // pre-allocated array[pool_size_]; frame_id = array index

    int free_head_;  // head of free-list  (-1 = empty)
    int free_tail_;  // tail of free-list
    int lru_head_;   // head of LRU list (least recently used, -1 = empty)
    int lru_tail_;   // tail of LRU list (most recently used, -1 = empty)

    ReplacementPolicy policy_ = ReplacementPolicy::LRU;
    int lru_k_ = 2;
    int64_t logical_time_ = 0;
    BufferPoolStats stats_;
    std::unordered_map<page_id_t, std::deque<int64_t>> access_history_;
    std::unordered_map<page_id_t, int64_t> last_evidence_time_;
    std::unordered_map<page_id_t, PageSemanticState> page_semantics_;
    std::unordered_map<page_id_t, MiniPageBuffer> mini_pages_;

    double evidence_interval_ewma_ = 1.0;
    bool sacr_use_structure_ = true;
    bool sacr_use_write_cost_ = true;
    double sacr_read_cost_ = 1.0;
    double sacr_write_cost_ = 1.0;
    double low_write_ratio_ = 0.25;
    double high_write_ratio_ = 8.0;
    bool use_regret_bit_planes_ = false;
    std::vector<sacr::Candidate> regret_candidates_;

    static constexpr int MINI_PAGE_FLUSH_THRESHOLD = PAGE_SIZE;
};
