#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
纯学术论文风格图表生成脚本（Matplotlib + Seaborn）
生成《通用Larger-than-Memory树形索引结构框架的设计与实现》全部 8 张论文/PPT 配图：
- 图1~图3：标准工程框图与流程图（白底黑框、菱形判断节点、正交折线箭头、零花哨渐变）
- 图4~图8：标准 IEEE/VLDB 风格 Matplotlib/Seaborn 实测数据图（纯白底、内向刻度、经典学术配色与柱状图纹理）
"""

import os
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.patches as patches
from matplotlib import font_manager
import seaborn as sns

# ---------------------------------------------------------------------------
# 中文字体与经典学术论文全局样式（白底、黑框、内向刻度）
# ---------------------------------------------------------------------------
for fp in [
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
]:
    if os.path.exists(fp):
        font_manager.fontManager.addfont(fp)

sns.set_theme(style="ticks", context="paper", font_scale=1.15)
plt.rcParams.update({
    "font.sans-serif": ["Noto Sans CJK JP", "Droid Sans Fallback", "DejaVu Sans"],
    "axes.unicode_minus": False,
    "figure.facecolor": "white",
    "axes.facecolor": "white",
    "axes.edgecolor": "black",
    "axes.linewidth": 0.9,
    "xtick.direction": "in",
    "ytick.direction": "in",
    "xtick.top": True,
    "ytick.right": True,
    "xtick.major.width": 0.8,
    "ytick.major.width": 0.8,
    "grid.color": "#D0D0D0",
    "grid.linestyle": "--",
    "grid.linewidth": 0.6,
    "legend.frameon": True,
    "legend.edgecolor": "#888888",
    "legend.facecolor": "white",
    "legend.framealpha": 1.0,
})

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIG_DATA_DIR = os.path.join(_ROOT, "data")
BENCH_DATA_DIR = os.path.join(_ROOT, "data")
OUT_DIR = os.path.join(_ROOT, "result", "paper_figures")
os.makedirs(OUT_DIR, exist_ok=True)


# ---------------------------------------------------------------------------
# 标准工程流程图绘图原语（直角矩形、菱形判定、正交折线箭头）
# ---------------------------------------------------------------------------
def rect_node(ax, cx, cy, w, h, text, fc="white", ec="black", lw=1.1,
              fontsize=9.2, bold=False, ls="-"):
    r = patches.Rectangle((cx - w / 2, cy - h / 2), w, h,
                          facecolor=fc, edgecolor=ec, linewidth=lw,
                          linestyle=ls, zorder=3)
    ax.add_patch(r)
    ax.text(cx, cy, text, ha="center", va="center", fontsize=fontsize,
            fontweight="bold" if bold else "normal", color="black",
            linespacing=1.28, zorder=4)


def diamond_node(ax, cx, cy, w, h, text, fc="#F7F7F7", ec="black", lw=1.1, fontsize=8.8):
    pts = [(cx, cy + h / 2), (cx + w / 2, cy), (cx, cy - h / 2), (cx - w / 2, cy)]
    poly = patches.Polygon(pts, closed=True, facecolor=fc, edgecolor=ec, linewidth=lw, zorder=3)
    ax.add_patch(poly)
    ax.text(cx, cy, text, ha="center", va="center", fontsize=fontsize,
            color="black", linespacing=1.18, zorder=4)


def ortho_arrow(ax, pts, label="", lx=None, ly=None, fontsize=8.4, lw=1.0, ls="-"):
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    if len(pts) > 2:
        ax.plot(xs[:-1], ys[:-1], color="black", lw=lw, ls=ls, zorder=4)
    ax.annotate("", xy=pts[-1], xytext=pts[-2],
                arrowprops=dict(arrowstyle="-|>", color="black", lw=lw, ls=ls,
                                shrinkA=0, shrinkB=0, mutation_scale=11),
                zorder=5)
    if label:
        mx = lx if lx is not None else (pts[0][0] + pts[-1][0]) / 2
        my = ly if ly is not None else (pts[0][1] + pts[-1][1]) / 2
        ax.text(mx, my, label, ha="center", va="center", fontsize=fontsize,
                color="black", zorder=6,
                bbox=dict(boxstyle="square,pad=0.12", fc="white", ec="none"))


# ===========================================================================
# 图1: 通用LTM树形索引三层解耦架构图（标准黑白灰学术框图）
# ===========================================================================
def fig1_architecture():
    fig, ax = plt.subplots(figsize=(11.0, 6.8), dpi=300)
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 6.6)
    ax.axis("off")

    # Layer 1 dashed group
    ax.add_patch(patches.Rectangle((0.3, 4.45), 9.4, 1.85, fc="#FAFAFA", ec="black", lw=1.0, ls="--", zorder=1))
    ax.text(0.45, 6.12, "Layer 1: 树形索引适配层（仅持有逻辑页号 page_id）", fontsize=9.8, fontweight="bold", va="center")
    rect_node(ax, 2.75, 5.25, 4.2, 1.15,
              "B+ 树核心原型（BPlusTree，已实现）\n"
              "GetValue / Insert / 节点分裂与根生长\n"
              "乐观蟹行 Pin 交接 · SetPageContext(Role, Depth)", fc="white", fontsize=8.8)
    rect_node(ax, 7.35, 5.25, 4.2, 1.15,
              "通用树形索引扩展接口（规划）\n"
              "R-Tree / Trie 多树型统一页式契约\n"
              "预留 Delete / Merge / RangeScan", fc="#F2F2F2", ls="--", fontsize=8.8)

    # Layer 2 dashed group
    ax.add_patch(patches.Rectangle((0.3, 1.85), 9.4, 2.15, fc="#FAFAFA", ec="black", lw=1.0, ls="--", zorder=1))
    ax.text(0.45, 3.82, "Layer 2: 固定预算缓冲池与 SACR 替换决策层（BufferPool，容量 B 帧）", fontsize=9.8, fontweight="bold", va="center")
    rect_node(ax, 1.85, 3.05, 2.75, 1.0,
              "帧管理与安全不变式\npage_table_ + LRUNode[B] O(1)\nPageGuard RAII (pin>0 禁淘汰)", fc="white", fontsize=8.4)
    rect_node(ax, 5.05, 3.05, 3.10, 1.0,
              "SACR 三证据联合淘汰引擎\nR(p): 扫描过滤 K=2 距离与 EWMA τ\nS(p): 深度 1/(d+1) · W(p): 脏页/小写", fc="#EEF4FA", fontsize=8.4)
    rect_node(ax, 8.20, 3.05, 2.65, 1.0,
              "MiniPage 小写聚合缓冲\nMiniWrite(pid, offset, data)\n满 4KB / 淘汰 / 显式刷新合并", fc="white", fontsize=8.4)
    rect_node(ax, 5.0, 2.20, 9.0, 0.45,
              "统一目标函数：Q(p)=1-[1-R(p)][1-0.65S(p)]   ->   L(p)=c_r·Q(p)+c_w·W(p)   ->   victim = arg min L(p)   [支持 ConfigureSACR 消融]",
              fc="white", fontsize=8.4, bold=True)

    # Layer 3 dashed group
    ax.add_patch(patches.Rectangle((0.3, 0.25), 9.4, 1.15, fc="#FAFAFA", ec="black", lw=1.0, ls="--", zorder=1))
    ax.text(0.45, 1.22, "Layer 3: 外存页存储管理层（DiskManager，4096B 定长页文件）", fontsize=9.8, fontweight="bold", va="center")
    rect_node(ax, 1.90, 0.68, 2.8, 0.58, "定长页寻址映射\noffset = page_id × 4096", fc="white", fontsize=8.5)
    rect_node(ax, 5.00, 0.68, 2.8, 0.58, "稀疏页分配与整页落盘\nAllocatePage() / WritePage()", fc="white", fontsize=8.5)
    rect_node(ax, 8.10, 0.68, 2.8, 0.58, "重启页号边界恢复\nnext_page_id = file_size / 4096", fc="white", fontsize=8.5)

    # Inter-layer orthogonal arrows
    ortho_arrow(ax, [(1.85, 4.68), (1.85, 3.55)], "FetchPage / NewPage / Unpin", lx=1.85, ly=4.22, fontsize=8.2)
    ortho_arrow(ax, [(4.20, 4.68), (4.20, 4.22), (5.05, 4.22), (5.05, 3.55)], "AccessKind + (Role, Depth)", lx=5.05, ly=4.22, fontsize=8.2)
    ortho_arrow(ax, [(8.20, 4.68), (8.20, 3.55)], "通用页契约(预留)", lx=8.20, ly=4.22, fontsize=8.0, ls="--")

    ortho_arrow(ax, [(3.22, 3.05), (3.50, 3.05)])
    ortho_arrow(ax, [(6.88, 3.05), (6.60, 3.05)])
    ortho_arrow(ax, [(5.05, 2.55), (5.05, 2.43)])

    ortho_arrow(ax, [(1.90, 1.98), (1.90, 0.97)], "ReadPage(pid)", lx=1.90, ly=1.62, fontsize=8.2)
    ortho_arrow(ax, [(5.00, 1.98), (5.00, 0.97)], "WritePage(pid)", lx=5.00, ly=1.62, fontsize=8.2)
    ortho_arrow(ax, [(8.10, 1.98), (8.10, 0.97)], "AllocatePage()", lx=8.10, ly=1.62, fontsize=8.2)

    out_path = os.path.join(OUT_DIR, "图1_通用LTM树形索引三层解耦架构图.png")
    plt.tight_layout(pad=0.2)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图2: B+树4KB页内存布局与分裂传播流程图（标准内存结构图 + 工程流程图）
# ===========================================================================
def fig2_bplus_layout_and_split():
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 6.6), dpi=300,
                                   gridspec_kw={"width_ratios": [1.0, 1.08]})

    # (a) 4096B Memory Layout Table-style Diagram
    ax1.set_xlim(0, 6)
    ax1.set_ylim(0, 7.2)
    ax1.axis("off")
    ax1.text(3.0, 6.95, "(a) 4096B 物理页与 BPlusTreeNodeHeader 内存布局",
             ha="center", va="center", fontsize=10.5, fontweight="bold")

    # Byte offset ruler on left
    offsets = [(6.35, "0 B"), (5.35, "16 B"), (1.55, "4016 B"), (0.55, "4096 B")]
    for y, lbl in offsets:
        ax1.text(0.58, y, lbl, ha="right", va="center", fontsize=8.3, family="monospace")
        ax1.plot([0.64, 0.78], [y, y], color="black", lw=0.8)

    # Header (16B)
    rect_node(ax1, 3.25, 5.85, 4.9, 1.0,
              "节点元数据头 Header (16 B)\n"
              "is_leaf_(1B+3B pad) | current_size_(4B) | max_size_=250(4B) | next_page_id_(4B)",
              fc="#EFEFEF", fontsize=8.2)

    # Slot array outer (4000B)
    ax1.add_patch(patches.Rectangle((0.80, 1.55), 4.9, 3.80, fc="white", ec="black", lw=1.1, zorder=2))
    ax1.text(3.25, 5.10, "定长有序槽位数组 array_[250]  (250 × 16 B = 4000 B)",
             ha="center", va="center", fontsize=8.8, fontweight="bold", zorder=3)
    rect_node(ax1, 3.25, 4.05, 4.45, 1.45,
              "叶节点模式 (is_leaf_ = true)\n"
              "array_[0..n-1] 存储有序 <Key(8B), Value(8B)>\n"
              "页内二分查找区间 [0, current_size_-1]\n"
              "next_page_id_ 串联右兄弟形成有序叶链", fc="#F7FAFC", fontsize=8.2)
    rect_node(ax1, 3.25, 2.40, 4.45, 1.45,
              "内部节点模式 (is_leaf_ = false)\n"
              "array_[0] = <0(占位), 最左子页 page_id>\n"
              "array_[1..n-1] = <分隔键 Key_i, 右子页 page_id_i>\n"
              "FindChildIndex() 在 [1, current_size_-1] 二分路由", fc="#FAFAFA", fontsize=8.2)

    # Padding (80B)
    rect_node(ax1, 3.25, 1.05, 4.9, 1.0,
              "页尾保留对齐空间 (80 B)\n"
              "sizeof(BPlusTreeNodeHeader) = 4016 B <= 4096 B (Test 4 断言通过)\n"
              "预留校验和 / 版本号扩展位", fc="#F2F2F2", ls="--", fontsize=8.1)

    # (b) Standard Engineering Flowchart with Diamond Decisions
    ax2.set_xlim(0, 6.8)
    ax2.set_ylim(0, 7.2)
    ax2.axis("off")
    ax2.text(3.4, 6.95, "(b) 插入溢出分裂传播与乐观蟹行 Pin 交接流程",
             ha="center", va="center", fontsize=10.5, fontweight="bold")

    rect_node(ax2, 3.4, 6.25, 5.2, 0.65,
              "1. 根下行(Optimistic Crabbing)：FetchPage -> SetPageContext\n记录 path.push({curr, depth}) -> 立即 Unpin 父页", fontsize=8.1)
    rect_node(ax2, 3.4, 5.25, 5.2, 0.62,
              "2. 叶节点二分查重；若无重复则 InsertAt() 有序插入槽位", fontsize=8.2)
    diamond_node(ax2, 3.4, 4.10, 3.6, 0.92, "current_size_ >=\nmax_size_(250)?", fontsize=8.2)

    rect_node(ax2, 5.85, 4.10, 1.65, 0.62, "Unpin(dirty=true)\n插入结束", fc="#F2F2F2", fontsize=8.0)

    rect_node(ax2, 3.4, 2.95, 5.2, 0.65,
              "3. NewPage 分配右兄弟，按 split_idx=size/2 对半分裂\n叶节点维护叶链并复制上推 / 内部节点推送，双方 Unpin(dirty)", fontsize=8.0)
    diamond_node(ax2, 3.4, 1.85, 2.7, 0.82, "path 为空?\n(分裂至根)", fontsize=8.2)

    rect_node(ax2, 1.35, 0.72, 2.45, 0.85,
              "弹出父页 ID 与深度\nFetch 父页并插入(up_key, new_pid)\n循环检验父页溢出", fontsize=7.9)
    rect_node(ax2, 5.25, 0.72, 2.75, 0.85,
              "NewPage 创建新根(depth=0)\n更新 root_page_id_，树高 +1\n同步 SetPageContext 刷新深度", fc="#EEF4FA", fontsize=7.9)

    ortho_arrow(ax2, [(3.4, 5.92), (3.4, 5.56)])
    ortho_arrow(ax2, [(3.4, 4.94), (3.4, 4.56)])
    ortho_arrow(ax2, [(5.20, 4.10), (5.02, 4.10), (5.02, 4.10)])  # placeholder skipped
    ortho_arrow(ax2, [(5.20, 4.10), (5.02, 4.10)])  # remove
    # Clean arrows for diamond 1
    ortho_arrow(ax2, [(3.4, 3.64), (3.4, 3.28)], "是(溢出)", lx=3.85, ly=3.46, fontsize=8.0)
    ortho_arrow(ax2, [(3.4, 2.62), (3.4, 2.26)])
    ortho_arrow(ax2, [(2.05, 1.85), (1.35, 1.85), (1.35, 1.15)], "否", lx=1.65, ly=1.98, fontsize=8.0)
    ortho_arrow(ax2, [(4.75, 1.85), (5.25, 1.85), (5.25, 1.15)], "是", lx=5.02, ly=1.98, fontsize=8.0)
    # Loop back from parent insert to overflow diamond
    ortho_arrow(ax2, [(0.12, 0.72), (0.12, 0.72)])
    ax2.plot([0.12, 0.12], [0.72, 4.10], color="black", lw=1.0, zorder=4)
    ax2.plot([0.12, 0.12], [0.72, 0.72], color="black", lw=1.0)
    ortho_arrow(ax2, [(0.12, 0.72), (0.12, 4.10), (1.60, 4.10)], "级联检查", lx=0.52, ly=2.55, fontsize=7.8)
    ax2.plot([0.12, 0.125], [0.72, 0.72], color="black", lw=1.0)

    out_path = os.path.join(OUT_DIR, "图2_B加树4KB页内存布局与分裂传播流程图.png")
    plt.tight_layout(pad=0.25)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# Fix clean right-branch arrow on fig2 by rewriting fig2 cleanly
def fig2_bplus_layout_and_split_clean():
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.0, 6.6), dpi=300,
                                   gridspec_kw={"width_ratios": [0.95, 1.15]})

    # (a) 4096B Memory Layout
    ax1.set_xlim(0, 6.0)
    ax1.set_ylim(0, 7.2)
    ax1.axis("off")
    ax1.text(3.15, 6.95, "(a) 4096B 物理页与 BPlusTreeNodeHeader 内存布局",
             ha="center", va="center", fontsize=10.4, fontweight="bold")

    for y, lbl in [(6.35, "0 B"), (5.35, "16 B"), (1.55, "4016 B"), (0.55, "4096 B")]:
        ax1.text(0.68, y, lbl, ha="right", va="center", fontsize=8.3, family="monospace")
        ax1.plot([0.74, 0.88], [y, y], color="black", lw=0.8)

    rect_node(ax1, 3.35, 5.85, 4.9, 1.0,
              "节点元数据头 Header (16 B)\n"
              "is_leaf_(1B+3B) | current_size_(4B) | max_size_=250(4B) | next_page_id_(4B)",
              fc="#EFEFEF", fontsize=8.1)

    ax1.add_patch(patches.Rectangle((0.90, 1.55), 4.9, 3.80, fc="white", ec="black", lw=1.1, zorder=2))
    ax1.text(3.35, 5.10, "定长有序槽位数组 array_[250]  (250 × 16 B = 4000 B)",
             ha="center", va="center", fontsize=8.7, fontweight="bold", zorder=3)
    rect_node(ax1, 3.35, 4.05, 4.45, 1.42,
              "叶节点模式 (is_leaf_ = true)\n"
              "array_[0..n-1] 存储有序 <Key(8B), Value(8B)>\n"
              "页内二分查找区间 [0, current_size_-1]\n"
              "next_page_id_ 串联右兄弟形成有序叶链", fc="#F7FAFC", fontsize=8.1)
    rect_node(ax1, 3.35, 2.40, 4.45, 1.42,
              "内部节点模式 (is_leaf_ = false)\n"
              "array_[0] = <0(占位), 最左子页 page_id>\n"
              "array_[1..n-1] = <分隔键 Key_i, 右子页 page_id_i>\n"
              "FindChildIndex() 在 [1, current_size_-1] 二分路由", fc="#FAFAFA", fontsize=8.1)

    rect_node(ax1, 3.35, 1.05, 4.9, 1.0,
              "页尾保留对齐空间 (80 B)\n"
              "sizeof(BPlusTreeNodeHeader) = 4016 B <= 4096 B (Test 4 断言通过)\n"
              "预留校验和 / 版本号扩展位", fc="#F2F2F2", ls="--", fontsize=8.0)

    # (b) Flowchart
    ax2.set_xlim(0, 7.6)
    ax2.set_ylim(0, 7.2)
    ax2.axis("off")
    ax2.text(3.8, 6.95, "(b) 插入溢出分裂传播与乐观蟹行 Pin 交接流程图",
             ha="center", va="center", fontsize=10.4, fontweight="bold")

    rect_node(ax2, 3.4, 6.25, 5.2, 0.65,
              "1. 根下行(Optimistic Crabbing)：FetchPage -> SetPageContext\n记录 path.push({curr, depth}) -> 立即 Unpin 父页", fontsize=8.1)
    rect_node(ax2, 3.4, 5.25, 5.2, 0.60,
              "2. 叶节点二分查重；若无重复则 InsertAt() 有序插入槽位", fontsize=8.2)
    diamond_node(ax2, 3.4, 4.10, 3.2, 0.92, "current_size_ >=\nmax_size_(250)?", fontsize=8.1)
    rect_node(ax2, 6.45, 4.10, 1.85, 0.65, "Unpin(dirty=true)\n插入完成", fc="#F2F2F2", fontsize=8.1)

    rect_node(ax2, 3.4, 2.95, 5.2, 0.65,
              "3. NewPage 分配右兄弟，按 split_idx=size/2 对半分裂\n叶节点复制上推并更新叶链 / 内部节点推送，双方 Unpin(dirty)", fontsize=8.0)
    diamond_node(ax2, 3.4, 1.85, 2.6, 0.80, "path 为空?\n(分裂至根)", fontsize=8.1)

    rect_node(ax2, 1.75, 0.68, 2.65, 0.85,
              "弹出父页 ID 与深度\nFetch 父页并插入(up_key, new_pid)\n回环检查父页溢出", fontsize=7.9)
    rect_node(ax2, 5.55, 0.68, 3.10, 0.85,
              "NewPage 创建新根(depth=0)\n更新 root_page_id_，树高 +1\n同步 SetPageContext 刷新深度", fc="#EEF4FA", fontsize=7.9)

    ortho_arrow(ax2, [(3.4, 5.92), (3.4, 5.55)])
    ortho_arrow(ax2, [(3.4, 4.95), (3.4, 4.56)])
    ortho_arrow(ax2, [(5.00, 4.10), (5.52, 4.10)], "否", lx=5.26, ly=4.26, fontsize=8.0)
    ortho_arrow(ax2, [(3.4, 3.64), (3.4, 3.28)], "是(溢出)", lx=3.88, ly=3.46, fontsize=8.0)
    ortho_arrow(ax2, [(3.4, 2.62), (3.4, 2.25)])
    ortho_arrow(ax2, [(2.10, 1.85), (1.75, 1.85), (1.75, 1.11)], "否", lx=1.92, ly=1.98, fontsize=8.0)
    ortho_arrow(ax2, [(4.70, 1.85), (5.55, 1.85), (5.55, 1.11)], "是", lx=5.12, ly=1.98, fontsize=8.0)
    ortho_arrow(ax2, [(0.42, 0.68), (0.18, 0.68), (0.18, 4.10), (1.80, 4.10)], "级联检查", lx=0.60, ly=2.55, fontsize=7.8)

    out_path = os.path.join(OUT_DIR, "图2_B加树4KB页内存布局与分裂传播流程图.png")
    plt.tight_layout(pad=0.25)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图3: SACR页面替换流程图（标准工程流程图：菱形判断 + 正交箭头）
# ===========================================================================
def fig3_sacr_flowchart():
    fig, ax = plt.subplots(figsize=(11.5, 7.0), dpi=300)
    ax.set_xlim(0, 11.2)
    ax.set_ylim(0, 7.0)
    ax.axis("off")

    # Top row: FetchPage -> Hit? -> Free Frame?
    rect_node(ax, 1.55, 6.25, 2.4, 0.68, "FetchPage(pid, AccessKind)\n查询 page_table_", fc="#EFEFEF", fontsize=8.5, bold=True)
    diamond_node(ax, 4.65, 6.25, 2.1, 0.85, "页表命中?", fontsize=8.6)
    rect_node(ax, 4.65, 5.05, 2.7, 0.65, "Hit 快路径：pin_count++\n移出 LRU 链并 RecordAccess", fc="#F2F2F2", fontsize=8.2)
    diamond_node(ax, 8.65, 6.25, 2.3, 0.85, "有空闲帧?\n(PopFromFree)", fontsize=8.4)
    rect_node(ax, 8.65, 5.05, 2.7, 0.65, "直接分配空闲帧\nReadPage 装入并更新页表", fc="#F2F2F2", fontsize=8.2)

    ortho_arrow(ax, [(2.75, 6.25), (3.60, 6.25)])
    ortho_arrow(ax, [(4.65, 5.82), (4.65, 5.38)], "是(Hit)", lx=5.08, ly=5.62, fontsize=8.1)
    ortho_arrow(ax, [(5.70, 6.25), (7.50, 6.25)], "否(Miss)", lx=6.60, ly=6.42, fontsize=8.1)
    ortho_arrow(ax, [(8.65, 5.82), (8.65, 5.38)], "是", lx=8.90, ly=5.62, fontsize=8.1)

    # SACR Engine dashed container
    ax.add_patch(patches.Rectangle((0.35, 1.65), 10.5, 2.85, fc="#FAFAFA", ec="black", lw=1.0, ls="--", zorder=1))
    ax.text(0.50, 4.30, "FindSACRVictim() 核心决策引擎：遍历未固定候选页集合 E = { p | pin_count(p) == 0 }  [O(B)]",
            fontsize=9.2, fontweight="bold", va="center")

    # Route "No free frame" cleanly into SACR box
    ortho_arrow(ax, [(9.80, 6.25), (10.55, 6.25), (10.55, 4.50)], "否(需淘汰)", lx=10.22, ly=5.40, fontsize=8.1)

    # Three evidence boxes
    rect_node(ax, 2.05, 3.45, 3.05, 1.12,
              "复用证据 R(p)\nScan 仅推时钟不进 K=2 历史\nR(p) = τ / (τ + Δ_K(p))\nτ ← 0.875τ + 0.125Δ_interval", fc="white", fontsize=8.0)
    rect_node(ax, 5.45, 3.45, 3.05, 1.12,
              "结构先验 S(p)\n由 SetPageContext 发布\n内部节点: S(p) = 1/(depth+1)\n叶/未知: 0 [可消融关闭]", fc="white", fontsize=8.0)
    rect_node(ax, 8.95, 3.45, 3.25, 1.12,
              "写回损失 W(p)\n干净=0；普通脏页=1\n含 MiniPage 缓冲 b 字节时:\nmax{dirty, 1+[1-min(1,b/P)]}", fc="white", fontsize=8.0)

    # Fusion & Unified Loss
    rect_node(ax, 3.75, 2.20, 4.8, 0.72,
              "Noisy-OR 再读概率代理融合\nQ(p) = 1 - [1 - R(p)] · [1 - 0.65 · S(p)]", fc="#EEF4FA", fontsize=8.3)
    rect_node(ax, 8.95, 2.20, 3.25, 0.72,
              "统一淘汰损失与牺牲页选择\nL(p) = c_r·Q(p) + c_w·W(p)\nvictim = arg min L(p) (同分取更早)", fc="#EEF4FA", fontsize=8.0, bold=True)

    ortho_arrow(ax, [(2.05, 2.89), (2.05, 2.56)])
    ortho_arrow(ax, [(5.45, 2.89), (5.45, 2.56)])
    ortho_arrow(ax, [(6.15, 2.20), (7.32, 2.20)])
    ortho_arrow(ax, [(8.95, 2.89), (8.95, 2.56)])

    # Bottom Execution Row
    rect_node(ax, 2.15, 0.75, 3.25, 0.92,
              "1. 小写合并与脏页落盘\nApplyMiniPageToFrame(victim)\n若 is_dirty_ 则 WritePage(4KB)", fc="white", fontsize=8.1)
    rect_node(ax, 5.75, 0.75, 3.25, 0.92,
              "2. 帧回收与目标页装入\n移除旧映射、Detach、ResetMemory\nReadPage(target)，置 pin=1", fc="white", fontsize=8.1)
    rect_node(ax, 9.25, 0.75, 3.05, 0.92,
              "3. 元数据更新与返回\npage_table_[target] = frame\nRecordAccess 并按需发布语义", fc="white", fontsize=8.1)

    ortho_arrow(ax, [(8.95, 1.84), (8.95, 1.44), (2.15, 1.44), (2.15, 1.21)], "锁定牺牲帧", lx=5.55, ly=1.44, fontsize=8.1)
    ortho_arrow(ax, [(3.78, 0.75), (4.12, 0.75)])
    ortho_arrow(ax, [(7.38, 0.75), (7.72, 0.75)])

    out_path = os.path.join(OUT_DIR, "图3_SACR联合淘汰模型与页面替换流程图.png")
    plt.tight_layout(pad=0.2)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图4: LTM基础性能与缓存悬崖特性分析（标准 Matplotlib 学术 2x2 图）
# ===========================================================================
def fig4_ltm_core_benchmarks():
    df_cp = pd.read_csv(os.path.join(BENCH_DATA_DIR, "cache_pressure_by_pool_size.csv"))
    df_ws = pd.read_csv(os.path.join(BENCH_DATA_DIR, "working_set_pressure.csv"))
    df_sr = pd.read_csv(os.path.join(BENCH_DATA_DIR, "sequential_vs_random.csv"))
    df_th = pd.read_csv(os.path.join(BENCH_DATA_DIR, "tree_height_evolution.csv"))
    df_lu = pd.read_csv(os.path.join(BENCH_DATA_DIR, "lookup_iops_by_scale.csv"))
    df_mx = pd.read_csv(os.path.join(BENCH_DATA_DIR, "mixed_workload.csv"))

    fig, axes = plt.subplots(2, 2, figsize=(11.5, 8.2), dpi=300)

    # (a) Cache pressure
    ax = axes[0, 0]
    g_cp = df_cp.groupby("PoolSize")["Throughput_IOPS"].agg(["mean", "std"]).reset_index()
    x_pos = np.arange(len(g_cp))
    bars = ax.bar(x_pos, g_cp["mean"] / 1e6, yerr=g_cp["std"] / 1e6, capsize=3,
                  color=["#4C72B0"] * 6 + ["#55A868"], edgecolor="black", lw=0.8, width=0.6)
    ax.axvline(5.5, color="black", linestyle="--", lw=1.0)
    ax.text(5.35, 19.0, "工作集边界\n(200 页)", ha="right", va="center", fontsize=8.8)
    for b, m in zip(bars, g_cp["mean"] / 1e6):
        ax.text(b.get_x() + b.get_width() / 2, m + 0.6, f"{m:.2f}",
                ha="center", va="bottom", fontsize=8.2)
    ax.set_xticks(x_pos)
    ax.set_xticklabels([str(p) for p in g_cp["PoolSize"]])
    ax.set_xlabel("缓冲池容量（帧，4KB/帧）")
    ax.set_ylabel("吞吐量 (Million IOPS)")
    ax.set_title("(a) 缓存压力与吞吐悬崖（工作集=200页）", fontsize=10.5, pad=6)
    ax.set_ylim(0, 27.5)
    ax.grid(axis="y")

    # (b) Working set vs pool size
    ax = axes[0, 1]
    g_ws = df_ws.groupby("WorksetSize")["Throughput_IOPS"].agg(["mean", "std"]).reset_index()
    x_ws = np.arange(len(g_ws))
    ax.errorbar(x_ws, g_ws["mean"] / 1e6, yerr=g_ws["std"] / 1e6, marker="o",
                color="#C44E52", lw=1.8, markersize=5.5, capsize=3, label="实测吞吐 (Pool=10帧)")
    ax.axvline(1.5, color="black", linestyle="--", lw=1.0)
    ax.text(1.62, 23.0, "WS > Pool\n降幅 22.6×", ha="left", va="center", fontsize=8.8)
    for xi, m in zip(x_ws, g_ws["mean"] / 1e6):
        ax.text(xi, m + 1.2, f"{m:.2f}", ha="center", va="bottom", fontsize=8.0)
    ax.set_xticks(x_ws)
    ax.set_xticklabels([str(w) for w in g_ws["WorksetSize"]])
    ax.set_xlabel("工作集大小（页）")
    ax.set_ylabel("吞吐量 (Million IOPS)")
    ax.set_title("(b) 工作集膨胀引发的性能断崖（Pool=10帧）", fontsize=10.5, pad=6)
    ax.set_ylim(0, 34)
    ax.legend(loc="upper right", fontsize=8.5)
    ax.grid(True)

    # (c) Sequential vs Random + Tree Height
    ax = axes[1, 0]
    g_seq = df_sr[df_sr["AccessPattern"] == "seq"].groupby("DataSize")["IOPS"].mean().reset_index()
    g_rnd = df_sr[df_sr["AccessPattern"] == "rand"].groupby("DataSize")["IOPS"].mean().reset_index()
    scales_lbl = ["10K", "50K", "100K", "500K", "1M"]
    x_sr = np.arange(len(scales_lbl))
    l1, = ax.plot(x_sr, g_seq["IOPS"] / 1e6, marker="s", lw=1.8, color="#4C72B0", markersize=5.5, label="顺序访问 IOPS")
    l2, = ax.plot(x_sr, g_rnd["IOPS"] / 1e6, marker="^", lw=1.8, color="#DD8452", markersize=5.5, label="随机访问 IOPS")
    for xi, ys, yr in zip(x_sr, g_seq["IOPS"] / 1e6, g_rnd["IOPS"] / 1e6):
        ax.text(xi, ys + 0.28, f"{ys:.2f}", ha="center", va="bottom", fontsize=8.0)
        ax.text(xi, yr + 0.25, f"{yr:.2f}", ha="center", va="bottom", fontsize=8.0)
    ax.set_xticks(x_sr)
    ax.set_xticklabels(scales_lbl)
    ax.set_xlabel("数据规模（键值对数，Pool=32帧）")
    ax.set_ylabel("吞吐量 (Million IOPS)")
    ax.set_ylim(0, 9.2)
    ax.grid(True)

    ax_r = ax.twinx()
    th_map = dict(zip(df_th["Scale"], df_th["Tree_Height"]))
    heights = [th_map[s] for s in [10000, 50000, 100000, 500000, 1000000]]
    l3, = ax_r.step(x_sr, heights, where="mid", color="#55A868", lw=1.6, linestyle=":", marker="D", markersize=5, label="B+ 树高（右轴）")
    ax_r.set_ylabel("B+ 树高（层）")
    ax_r.set_ylim(0.5, 4.5)
    ax_r.set_yticks([1, 2, 3, 4])
    ax.legend(handles=[l1, l2, l3], loc="upper right", fontsize=8.2)
    ax.set_title("(c) 顺序/随机吞吐对比与树高演进", fontsize=10.5, pad=6)

    # (d) Point Lookup vs Mixed Workload
    ax = axes[1, 1]
    g_lu = df_lu.groupby("Scale")["Lookup_IOPS"].mean().reset_index()
    ax.plot(g_lu["Scale"], g_lu["Lookup_IOPS"] / 1e6, marker="o", lw=1.8, color="#4C72B0", markersize=5.5, label="纯随机点查 (64帧)")
    ax.plot(df_mx["Scale"], df_mx["Mixed_IOPS"] / 1e6, marker="s", lw=1.8, color="#8172B3", markersize=5.5, linestyle="--", label="混合负载 30%插/50%查/20%改 (64帧)")
    ax.set_xscale("log")
    for s, v in zip(g_lu["Scale"], g_lu["Lookup_IOPS"] / 1e6):
        if s == 1000:
            ax.text(s, v + 0.25, f"{v:.2f}", ha="center", va="bottom", fontsize=8.0)
        else:
            ax.text(s, v - 0.25, f"{v:.2f}", ha="center", va="top", fontsize=8.0)
    for s, v in zip(df_mx["Scale"], df_mx["Mixed_IOPS"] / 1e6):
        ax.text(s, v + 0.25, f"{v:.2f}", ha="center", va="bottom", fontsize=8.0)
    ax.set_xlabel("数据规模（对数坐标，键值对数）")
    ax.set_ylabel("吞吐量 (Million IOPS)")
    ax.set_title("(d) 点查与混合负载随规模扩展的吞吐变化", fontsize=10.5, pad=6)
    ax.set_ylim(-0.4, 9.0)
    ax.legend(loc="upper right", fontsize=8.2)
    ax.grid(True, which="both")

    out_path = os.path.join(OUT_DIR, "图4_LTM基础性能与缓存悬崖特性分析.png")
    plt.tight_layout(pad=1.0)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图5: 抗扫描污染与MiniPage小写聚合效果对比（标准学术双栏图）
# ===========================================================================
def fig5_scan_and_minipage():
    df_sp = pd.read_csv(os.path.join(BENCH_DATA_DIR, "scan_pollution_lru_vs_lruk.csv"))
    df_waf = pd.read_csv(os.path.join(BENCH_DATA_DIR, "write_amplification.csv"))
    df_mp = pd.read_csv(os.path.join(BENCH_DATA_DIR, "mini_page_write_buffer.csv"))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.2, 4.5), dpi=300)

    # (a) Scan pollution
    g_sp = df_sp.groupby("Policy").agg(
        hit_mean=("HotHitRate", "mean"),
        evict_mean=("Evictions", "mean"),
        iops_mean=("Throughput_IOPS", "mean"),
    ).reindex(["LRU", "LRU-K"]).reset_index()

    x = np.arange(2)
    bars = ax1.bar(x, g_sp["hit_mean"] * 100, width=0.42, color=["#C44E52", "#4C72B0"],
                   edgecolor="black", lw=0.9, hatch=["///", ""])
    for b, hr, ev, iops in zip(bars, g_sp["hit_mean"] * 100, g_sp["evict_mean"], g_sp["iops_mean"] / 1e6):
        ax1.text(b.get_x() + b.get_width() / 2, hr + 3.0,
                 f"命中率: {hr:.0f}%\n淘汰: {ev:.0f} 页\n吞吐: {iops:.2f}M IOPS",
                 ha="center", va="bottom", fontsize=8.6)
    ax1.set_xticks(x)
    ax1.set_xticklabels(["LRU (无扫描语义)", "LRU-K (带 Scan 提示)"])
    ax1.set_ylabel("突发扫描后热点页留存命中率 (%)")
    ax1.set_ylim(0, 128)
    ax1.set_title("(a) 512 页突发扫描冲击 16 帧缓冲池对比", fontsize=10.4, pad=6)
    ax1.grid(axis="y")

    # (b) WAF + MiniPage
    ax2.plot(df_waf["UpdateSize"], df_waf["WAF"], marker="o", lw=1.8, color="#C44E52",
             markersize=6, label="整页写回 (WAF = 4096B / UpdateSize)")
    for u, w in zip(df_waf["UpdateSize"], df_waf["WAF"]):
        ax2.text(u, w * 1.25, f"{int(w)}×", ha="center", va="bottom", fontsize=8.5)

    mp_waf = df_mp.loc[df_mp["Mode"] == "MiniPage", "WAF"].values[0]
    ax2.scatter([8], [mp_waf], s=85, marker="s", color="#55A868", edgecolor="black", lw=0.9, zorder=6,
                label="Mini-Page 聚合 (4096×8B)")
    ax2.annotate("Mini-Page: WAF=1×\n(物理写 16MB→32KB)",
                 xy=(8, mp_waf), xytext=(36, 2.3),
                 arrowprops=dict(arrowstyle="-|>", color="black", lw=1.0),
                 fontsize=8.5, bbox=dict(boxstyle="square,pad=0.25", fc="white", ec="black", lw=0.7))

    ax2.set_xscale("log", base=2)
    ax2.set_yscale("log", base=2)
    ax2.set_xticks(df_waf["UpdateSize"])
    ax2.set_xticklabels([f"{u}B" for u in df_waf["UpdateSize"]])
    ax2.set_yticks([1, 2, 4, 16, 64, 256, 512])
    ax2.set_yticklabels(["1×", "2×", "4×", "16×", "64×", "256×", "512×"])
    ax2.set_xlabel("单次逻辑更新粒度 (字节)")
    ax2.set_ylabel("页粒度写放大因子 WAF")
    ax2.set_ylim(0.6, 1200)
    ax2.set_title("(b) 小粒度更新写放大与 Mini-Page 聚合收益", fontsize=10.4, pad=6)
    ax2.legend(loc="upper right", fontsize=8.2)
    ax2.grid(True, which="both")

    out_path = os.path.join(OUT_DIR, "图5_抗扫描污染与MiniPage小写聚合效果对比.png")
    plt.tight_layout(pad=1.0)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图6: SACR多策略基线与消融实验对比（标准学术柱状图 + 纹理区分）
# ===========================================================================
def fig6_sacr_ablation():
    df = pd.read_csv(os.path.join(ORIG_DATA_DIR, "sacr_ablation.csv"))
    policies = ["LRU", "LRU-K", "Semantic-LRU-K", "SACR-R", "SACR-RS", "SACR-RSW"]
    workloads = ["scan-heavy", "balanced", "update-heavy"]
    wl_labels = ["扫描偏重 (50/35/15)", "均衡负载 (50/25/25)", "更新偏重 (45/10/45)"]
    colors = ["#CCCCCC", "#969696", "#4C72B0", "#64B5CD", "#55A868", "#DD8452"]
    hatches = ["", "//", "", "..", "\\\\", "xx"]

    g = df.groupby(["Workload", "Policy"]).agg(
        cost_mean=("WeightedIOCost", "mean"),
        cost_std=("WeightedIOCost", "std"),
        miss_mean=("Misses", "mean"),
        flush_mean=("DirtyFlushes", "mean"),
    ).reset_index()

    fig = plt.figure(figsize=(11.8, 7.8), dpi=300)
    gs = fig.add_gridspec(2, 2, height_ratios=[1.2, 1.0], hspace=0.36, wspace=0.24)

    # (a) Grouped bar chart
    ax_top = fig.add_subplot(gs[0, :])
    x = np.arange(len(workloads))
    width = 0.13
    for i, pol in enumerate(policies):
        sub = g[g["Policy"] == pol].set_index("Workload").reindex(workloads)
        offset = (i - 2.5) * width
        bars = ax_top.bar(x + offset, sub["cost_mean"] / 1000, width=width * 0.92,
                          yerr=sub["cost_std"] / 1000, capsize=2,
                          label=pol, color=colors[i], edgecolor="black", lw=0.7, hatch=hatches[i])
        for b, val in zip(bars, sub["cost_mean"] / 1000):
            ax_top.text(b.get_x() + b.get_width() / 2, val + 0.9, f"{val:.1f}",
                        ha="center", va="bottom", fontsize=7.6)

    for wi, wl in enumerate(workloads):
        sem = g[(g["Workload"] == wl) & (g["Policy"] == "Semantic-LRU-K")]["cost_mean"].values[0]
        rsw = g[(g["Workload"] == wl) & (g["Policy"] == "SACR-RSW")]["cost_mean"].values[0]
        pct = (sem - rsw) / sem * 100
        ax_top.annotate(f"-{pct:.1f}% vs Sem-LRU-K",
                        xy=(wi + 2.5 * width, rsw / 1000 + 3.0),
                        xytext=(wi + 2.5 * width, sem / 1000 + 7.5),
                        ha="center", va="bottom", fontsize=8.2,
                        arrowprops=dict(arrowstyle="-|>", color="black", lw=0.9))

    ax_top.set_xticks(x)
    ax_top.set_xticklabels(wl_labels)
    ax_top.set_ylabel("加权 I/O 损失 (千页代价)")
    ax_top.set_ylim(0, 76)
    ax_top.set_title("(a) 三类工作负载下 6 种替换策略的加权 I/O 损失对比 (c_w/c_r = 4，3次均值)", fontsize=10.5, pad=6)
    ax_top.legend(loc="upper right", ncol=3, fontsize=8.4)
    ax_top.grid(axis="y")

    # (b) Structural ablation
    ax_bl = fig.add_subplot(gs[1, 0])
    s_gains = []
    for wl in workloads:
        r_val = g[(g["Workload"] == wl) & (g["Policy"] == "SACR-R")]["cost_mean"].values[0]
        rs_val = g[(g["Workload"] == wl) & (g["Policy"] == "SACR-RS")]["cost_mean"].values[0]
        s_gains.append((r_val - rs_val) / r_val * 100)
    bars_s = ax_bl.bar(np.arange(3), s_gains, width=0.45, color="#55A868", edgecolor="black", lw=0.8, hatch="\\\\")
    for b, pct in zip(bars_s, s_gains):
        ax_bl.text(b.get_x() + b.get_width() / 2, pct + 0.12, f"-{pct:.2f}%",
                   ha="center", va="bottom", fontsize=8.8)
    ax_bl.set_xticks(np.arange(3))
    ax_bl.set_xticklabels(["扫描偏重", "均衡负载", "更新偏重"])
    ax_bl.set_ylabel("加权损失独立降幅 (%)")
    ax_bl.set_ylim(0, 4.3)
    ax_bl.set_title("(b) 结构先验 S(p) 独立消融 (SACR-RS vs SACR-R)", fontsize=10.2, pad=6)
    ax_bl.grid(axis="y")

    # (c) Stacked Read/Write decomposition
    ax_br = fig.add_subplot(gs[1, 1])
    sub_u = g[g["Workload"] == "update-heavy"].set_index("Policy").reindex(policies)
    x_p = np.arange(len(policies))
    read_part = sub_u["miss_mean"].values / 1000
    write_part = sub_u["flush_mean"].values * 4.0 / 1000
    ax_br.bar(x_p, read_part, width=0.52, color="#4C72B0", edgecolor="black", lw=0.7, label="缺页读代价 (N_read × 1)")
    ax_br.bar(x_p, write_part, bottom=read_part, width=0.52, color="#DD8452", edgecolor="black", lw=0.7, hatch="///", label="脏页写回代价 (N_write × 4)")
    for xi, r, w in zip(x_p, read_part, write_part):
        ax_br.text(xi, r + w + 1.2, f"{r+w:.1f}", ha="center", va="bottom", fontsize=8.1)
    ax_br.set_xticks(x_p)
    ax_br.set_xticklabels(["LRU", "LRU-K", "Sem-\nLRU-K", "SACR-R", "SACR-RS", "SACR-\nRSW"], fontsize=8.4)
    ax_br.set_ylabel("加权代价构成 (千页代价)")
    ax_br.set_ylim(0, 68)
    ax_br.set_title("(c) 更新偏重负载下读/写代价分解", fontsize=10.2, pad=6)
    ax_br.legend(loc="upper right", fontsize=8.0)
    ax_br.grid(axis="y")

    out_path = os.path.join(OUT_DIR, "图6_SACR多策略基线与消融实验对比.png")
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图7: 写读代价比敏感性与相变边界分析（标准学术折线 + 双轴图）
# ===========================================================================
def fig7_cost_sensitivity():
    df = pd.read_csv(os.path.join(ORIG_DATA_DIR, "sacr_cost_sensitivity.csv"))
    g = df.groupby(["WriteCost", "Policy"]).agg(
        cost_mean=("WeightedIOCost", "mean"),
        flush_mean=("DirtyFlushes", "mean"),
    ).reset_index()

    ratios = sorted(df["WriteCost"].unique())
    rs = g[g["Policy"] == "SACR-RS"].set_index("WriteCost").reindex(ratios)
    rsw = g[g["Policy"] == "SACR-RSW"].set_index("WriteCost").reindex(ratios)

    d2 = rsw.loc[2.0, "cost_mean"] - rs.loc[2.0, "cost_mean"]
    d4 = rsw.loc[4.0, "cost_mean"] - rs.loc[4.0, "cost_mean"]
    crossover = 2.0 + (4.0 - 2.0) * d2 / (d2 - d4)
    cross_y = rs.loc[2.0, "cost_mean"] + (rs.loc[4.0, "cost_mean"] - rs.loc[2.0, "cost_mean"]) * (crossover - 2.0) / 2.0

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.5, 4.6), dpi=300)

    # (a) Crossover Curve
    ax1.plot(ratios, rs["cost_mean"] / 1000, marker="o", lw=1.9, color="#4C72B0", markersize=6, label="SACR-RS (不含写回项)")
    ax1.plot(ratios, rsw["cost_mean"] / 1000, marker="s", lw=1.9, color="#C44E52", linestyle="--", markersize=6, label="SACR-RSW (含写回项 W)")
    ax1.axvline(crossover, color="black", linestyle=":", lw=1.2)
    ax1.scatter([crossover], [cross_y / 1000], s=60, color="black", zorder=6)
    ax1.annotate(f"相变交点 c_w/c_r ≈ {crossover:.3f}",
                 xy=(crossover, cross_y / 1000), xytext=(1.65, 32.5),
                 arrowprops=dict(arrowstyle="-|>", color="black", lw=1.0),
                 fontsize=8.6, bbox=dict(boxstyle="square,pad=0.22", fc="white", ec="black", lw=0.7))

    for r in ratios:
        ys = rs.loc[r, "cost_mean"] / 1000
        yw = rsw.loc[r, "cost_mean"] / 1000
        ax1.text(r, ys - 1.3 if r < 3 else ys + 0.85, f"{ys:.1f}", ha="center", va="center", fontsize=8.0, color="#4C72B0")
        ax1.text(r, yw + 1.0 if r < 3 else yw - 1.3, f"{yw:.1f}", ha="center", va="center", fontsize=8.0, color="#C44E52")

    ax1.set_xlim(0.15, 4.25)
    ax1.set_ylim(12, 36.5)
    ax1.set_xticks(ratios)
    ax1.set_xticklabels([f"{r:g}" for r in ratios])
    ax1.set_xlabel("写读代价比 c_w / c_r")
    ax1.set_ylabel("平均加权 I/O 损失 (千页代价)")
    ax1.set_title("(a) SACR-RS 与 SACR-RSW 损失曲线及相变交点", fontsize=10.4, pad=6)
    ax1.legend(loc="lower right", fontsize=8.2)
    ax1.grid(True)

    # (b) Relative Cost Change + Dirty Flushes
    x = np.arange(len(ratios))
    rel_change = (rsw["cost_mean"].values - rs["cost_mean"].values) / rs["cost_mean"].values * 100
    bar_colors = ["#C44E52" if v > 0 else "#55A868" for v in rel_change]
    bar_hatches = ["///" if v > 0 else "" for v in rel_change]
    bars = ax2.bar(x, rel_change, width=0.45, color=bar_colors, edgecolor="black", lw=0.8)
    for b, h in zip(bars, bar_hatches):
        b.set_hatch(h)
    ax2.axhline(0, color="black", lw=0.9)
    for b, v in zip(bars, rel_change):
        va = "bottom" if v >= 0 else "top"
        off = 2.0 if v >= 0 else -3.0
        ax2.text(b.get_x() + b.get_width() / 2, v + off, f"{v:+.1f}%", ha="center", va=va, fontsize=8.4)

    ax2_r = ax2.twinx()
    ax2_r.plot(x, rsw["flush_mean"].values, marker="D", lw=1.7, color="#8172B3", linestyle="-.", markersize=5.5,
               label="SACR-RSW 脏页写回数 (右轴)")
    for xi, fl in zip(x, rsw["flush_mean"].values):
        x_off = -0.10 if xi == 4 else 0.08
        ha_align = "right" if xi == 4 else "left"
        ax2_r.text(xi + x_off, fl + 220, f"{int(round(fl))}", ha=ha_align, va="bottom", fontsize=8.0, color="#4B3F72")
    ax2_r.set_ylabel("SACR-RSW 脏页写回数 (页)")
    ax2_r.set_ylim(-1100, 4800)

    ax2.set_xticks(x)
    ax2.set_xticklabels([f"{r:g}" for r in ratios])
    ax2.set_xlabel("写读代价比 c_w / c_r")
    ax2.set_ylabel("RSW 相对 RS 损失变化率 (%)")
    ax2.set_ylim(-25, 82)
    ax2.set_title("(b) 写感知项净损失变化率与脏页写回骤降", fontsize=10.4, pad=6)
    ax2_r.legend(loc="upper right", fontsize=8.0)
    ax2.grid(axis="y")

    out_path = os.path.join(OUT_DIR, "图7_写读代价比敏感性与相变边界分析.png")
    plt.tight_layout(pad=1.0)
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


# ===========================================================================
# 图8: 策略决策CPU开销与加权IO损失帕累托权衡（标准学术三联散点图）
# ===========================================================================
def fig8_cpu_io_tradeoff():
    df = pd.read_csv(os.path.join(ORIG_DATA_DIR, "sacr_ablation.csv"))
    policies = ["LRU", "LRU-K", "Semantic-LRU-K", "SACR-R", "SACR-RS", "SACR-RSW"]
    workloads = ["scan-heavy", "balanced", "update-heavy"]
    wl_titles = ["(a) 扫描偏重 (50/35/15)", "(b) 均衡负载 (50/25/25)", "(c) 更新偏重 (45/10/45)"]
    p_colors = {"LRU": "#7F7F7F", "LRU-K": "#8C564B", "Semantic-LRU-K": "#4C72B0",
                "SACR-R": "#64B5CD", "SACR-RS": "#55A868", "SACR-RSW": "#C44E52"}
    p_markers = {"LRU": "o", "LRU-K": "v", "Semantic-LRU-K": "s",
                 "SACR-R": "D", "SACR-RS": "^", "SACR-RSW": "*"}

    g = df.groupby(["Workload", "Policy"]).agg(
        cost_mean=("WeightedIOCost", "mean"),
        iops_mean=("Throughput_IOPS", "mean"),
    ).reset_index()

    fig, axes = plt.subplots(1, 3, figsize=(12.2, 4.2), dpi=300)

    offsets_map = {
        "scan-heavy": {
            "LRU": (0, 10), "Semantic-LRU-K": (0, 10), "LRU-K": (24, 2),
            "SACR-R": (-24, -2), "SACR-RS": (25, -4), "SACR-RSW": (0, -14),
        },
        "balanced": {
            "LRU": (0, 10), "Semantic-LRU-K": (0, 10), "LRU-K": (24, 0),
            "SACR-R": (25, -3), "SACR-RS": (27, -4), "SACR-RSW": (0, -14),
        },
        "update-heavy": {
            "LRU": (0, 10), "Semantic-LRU-K": (0, 10), "LRU-K": (26, 3),
            "SACR-R": (30, -8), "SACR-RS": (-24, -12), "SACR-RSW": (0, -14),
        },
    }

    for idx, (ax, wl, title) in enumerate(zip(axes, workloads, wl_titles)):
        sub = g[g["Workload"] == wl].set_index("Policy").reindex(policies)
        for pol in policies:
            cx = sub.loc[pol, "cost_mean"] / 1000
            cy = sub.loc[pol, "iops_mean"] / 1e6
            sz = 135 if pol == "SACR-RSW" else 65
            ax.scatter([cx], [cy], s=sz, color=p_colors[pol], marker=p_markers[pol],
                       edgecolor="black", lw=0.7, label=pol, zorder=5)
            ox, oy = offsets_map[wl][pol]
            ax.annotate(pol, xy=(cx, cy), xytext=(ox, oy), textcoords="offset points",
                        ha="center", va="center", fontsize=7.6,
                        arrowprops=dict(arrowstyle="-", color="#666666", lw=0.5) if abs(ox) > 15 else None)

        sem_iops = sub.loc["Semantic-LRU-K", "iops_mean"]
        rsw_iops = sub.loc["SACR-RSW", "iops_mean"]
        cpu_drop = (sem_iops - rsw_iops) / sem_iops * 100
        sem_cost = sub.loc["Semantic-LRU-K", "cost_mean"]
        rsw_cost = sub.loc["SACR-RSW", "cost_mean"]
        io_drop = (sem_cost - rsw_cost) / sem_cost * 100

        ax.annotate("", xy=(rsw_cost / 1000, rsw_iops / 1e6),
                    xytext=(sem_cost / 1000, sem_iops / 1e6),
                    arrowprops=dict(arrowstyle="-|>", color="black", lw=1.0, linestyle="--"))
        ax.text(0.96, 0.06, f"I/O -{io_drop:.1f}% | CPU -{cpu_drop:.1f}%",
                transform=ax.transAxes, ha="right", va="bottom", fontsize=7.8,
                bbox=dict(boxstyle="square,pad=0.22", fc="white", ec="#888888", lw=0.7))

        ax.set_xlabel("加权 I/O 损失 (千页代价)")
        if idx == 0:
            ax.set_ylabel("缓冲层 CPU 吞吐 (Million IOPS)")
        ax.set_title(title, fontsize=10.2, pad=6)
        ax.margins(x=0.18, y=0.22)
        ax.grid(True)

    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=6, fontsize=8.4, bbox_to_anchor=(0.5, -0.04))

    out_path = os.path.join(OUT_DIR, "图8_策略决策CPU开销与加权IO损失帕累托权衡.png")
    plt.tight_layout(rect=[0, 0.05, 1, 1.0])
    plt.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print("Saved:", out_path)


if __name__ == "__main__":
    fig1_architecture()
    fig2_bplus_layout_and_split_clean()
    fig3_sacr_flowchart()
    fig4_ltm_core_benchmarks()
    fig5_scan_and_minipage()
    fig6_sacr_ablation()
    fig7_cost_sensitivity()
    fig8_cpu_io_tradeoff()
