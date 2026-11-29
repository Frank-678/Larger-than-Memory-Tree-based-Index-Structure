# 代码阅读指南

## 建议阅读顺序

1. `src/main.cpp`：了解 `--tests`、`--benchmarks`、`--research`、`--all` 四种入口；
2. `include/common.h` 与 `include/page.h`：确认页大小、页号和内存布局；
3. `include/disk_manager.h` → `src/disk_manager.cpp`：理解页号如何映射到文件偏移；
4. `include/buffer_pool.h` → `src/buffer_pool.cpp`：理解页表、帧、pin/unpin、淘汰与写回；
5. `include/bplus_tree.h` → `src/bplus_tree.cpp`：跟踪插入、查找、分裂和根生长；
6. `src/correctness_tests.cpp`：通过基本验证反向理解模块边界；
7. `src/benchmark_tests.cpp`：重点阅读 SACR 基线、消融与代价敏感性实验；
8. `scripts/benchmark_visualizer.py`：了解原有 CSV 的可视化路径。

## 十分钟理解核心链路

一次点查可以概括为：

```text
BPlusTree::Find
  → BufferPool::FetchPage(page_id)
  → 页已缓存：增加 pin_count
  → 页不在缓存：选择可淘汰帧并调用 DiskManager::ReadPage
  → 在页内二分查找
  → PageGuard / UnpinPage 释放页面引用
```

一次插入在叶节点满时会：

```text
定位叶节点 → 插入键值 → 叶分裂 → 分隔键上推
→ 父节点可能继续分裂 → 必要时创建新根
```

## 模块职责

### DiskManager

- 每页固定 4096 字节；
- `page_id × PAGE_SIZE` 得到文件偏移；
- 分配单调递增页号；
- 重启后按文件大小恢复下一页号边界。

它不理解 B+ 树节点，也不负责缓存策略。

### BufferPool

- 预分配固定数量的内存帧；
- 哈希页表将 `page_id` 映射到帧；
- `pin_count > 0` 的页面不可淘汰；
- 脏页在淘汰或刷新时写回；
- 支持普通 LRU、LRU-K、扫描提示、PageGuard 和 mini-page 缓冲。

### BPlusTree

- 节点直接存放在 4KB 页面中；
- 每页约 250 个定长槽位；
- 叶节点保存键值，内部节点保存分隔键与子页号；
- 支持插入、点查、节点分裂和多层生长。

## SACR 学术方法

SACR 联合三类候选页证据：

- `ReuseEvidence`：使用扫描过滤的 K 距离与在线时间尺度；
- `StructuralPrior`：对 B+ 树内部节点按深度提供结构先验；
- `WriteLoss`：结合脏标志和小写剩余聚合空间；
- `FindSACRVictim`：使用可标定读写代价计算联合损失并选择最小者。

`ConfigureSACR` 可独立关闭结构项和写代价项，对应 `SACR-R`、`SACR-RS` 与 `SACR-RSW` 的消融实验。

## 实验载体的原有扩展

### 1. LRU-K 抗扫描污染

普通 LRU 只记最近一次访问，顺序扫描会把一次性冷页挤入缓存。LRU-K 维护最近 K 次访问，并把扫描访问与常规访问区分，优先淘汰历史不足或反向 K 距离更大的页面。

### 2. mini-page 小写合并

`MiniWrite` 暂存“页号 + 偏移 + 字节串”，在阈值、显式刷新或页面淘汰时合并到完整页镜像。它验证了减少重复整页写入的路径；CSV 中的 WAF 是字节模型估算，不是 SSD 实测。

### 3. PageGuard 与 pin 交接

`PageGuard` 使用 RAII 在析构时自动 unpin。树遍历采用逐层交接：获得子页后释放父页，避免小缓冲池因为 pin 泄漏而耗尽可淘汰帧。

## 修改代码时先守住四条规则

1. 页结构必须能完整放入 4096 字节；
2. 每次成功 `FetchPage` 都必须有对应 unpin；
3. 修改页面后要把 dirty 状态传回缓冲池；
4. 不要把页内裸指针跨越 unpin 或淘汰边界长期保存。

## 当前边界

本版本没有 WAL/checkpoint、完整 root 持久化、真正并发、删除、范围扫描和 R 树插件。继续扩展时，建议优先加入 superblock 与 root 持久化，再实现 WAL/checkpoint，最后再引入 latch、版本校验和更完整的 mini-page 机制。
