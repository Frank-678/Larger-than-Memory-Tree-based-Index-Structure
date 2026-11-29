# SACR 结构感知代价替换研究原型

本项目以固定预算的 4KB 页式 B+ 树为载体，研究如何联合使用访问意图、树层级和写回代价选择淘汰页。

新增方法为 SACR（Structure-Aware Cost Replacement）。对候选页 `p`，它建模：

- `R(p)`：扫描过滤的 K 距离复用证据；
- `S(p)`：内部节点与树深度给出的结构先验；
- `W(p)`：脏页和小写聚合空间给出的写回损失。

读写代价 `c_r` 与 `c_w` 将三类证据转化为联合淘汰损失。实现支持关闭结构项或写代价项，用于消融实验。

## 直接运行研究实验

```bash
g++ -std=c++17 -O2 -Iinclude \
  src/main.cpp src/disk_manager.cpp src/buffer_pool.cpp \
  src/bplus_tree.cpp src/correctness_tests.cpp src/benchmark_tests.cpp \
  -o ltm_index

./ltm_index --research
```

输出：

- `data/sacr_ablation.csv`：LRU、LRU-K、语义 LRU-K 与 SACR 三级消融；
- `data/sacr_cost_sensitivity.csv`：读写代价比敏感性。

若已安装 Python、pandas 和 matplotlib，可重新生成 SACR 学术图表：

```bash
python3 scripts/sacr_visualizer.py
```

Linux/macOS 也可运行 `bash scripts/run.sh`，Windows 可运行 `scripts\run.bat`。若安装 CMake，可使用标准 CMake 构建；否则脚本会尝试使用 `g++` 或 `clang++`。

## 目录结构

```text
include/            头文件
src/                实现与测试入口
data/               实测 CSV（运行基准测试会写回此目录）
result/
  paper_figures/    论文/答辩用图（图1–图8）
  plots/            可视化脚本输出的图表
scripts/            构建运行脚本与 Python 绘图脚本
docs/               结题报告、答辩 PPT 与流程图代码
```

## 代码阅读顺序

1. `include/buffer_pool.h`：SACR 的策略、访问类型、页角色与配置接口；
2. `src/buffer_pool.cpp`：`ReuseEvidence`、`StructuralPrior`、`WriteLoss` 和 `FindSACRVictim`；
3. `src/bplus_tree.cpp`：B+ 树如何发布页角色与深度；
4. `src/benchmark_tests.cpp`：`Benchmark_SACR_Ablation` 与 `Benchmark_SACR_Cost_Sensitivity`；
5. `scripts/sacr_visualizer.py`：由两份研究 CSV 生成模型图、损失对比和消融/相变图；
6. `CODE_GUIDE.md`：更详细的模块边界。

## 基础载体

- `DiskManager`：4KB 定长页 I/O、页号分配与文件边界恢复；
- `BufferPool`：固定帧预算、页表、pin/unpin、脏页写回与候选页替换；
- `BPlusTree`：插入、点查、节点分裂与多层生长；
- `PageGuard`：使用 RAII 管理页面引用生命期；
- `MiniPageBuffer`：在页镜像写回前聚合小写记录。

这些组件为 SACR 提供实验载体，不单独作为本次学术创新声明。

## 边界

当前原型尚未实现完整 WAL/checkpoint、根元数据恢复、真正多线程并发、删除和范围扫描 API。SACR 的实验指标是页粒度加权 I/O 损失，不是真实 SSD 延迟或设备级写放大。
