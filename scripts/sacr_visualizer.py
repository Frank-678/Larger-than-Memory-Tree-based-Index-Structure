from __future__ import annotations

from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.patches import FancyArrowPatch, Rectangle

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'data'
OUT = ROOT / 'result' / 'plots'
OUT.mkdir(parents=True, exist_ok=True)

plt.rcParams.update({
    'font.family': 'sans-serif',
    'font.sans-serif': ['Noto Serif CJK SC', 'Noto Serif SC', 'Microsoft YaHei', 'SimSun', 'DejaVu Sans'],
    'axes.unicode_minus': False,
    'font.size': 9,
    'axes.titlesize': 10,
    'axes.labelsize': 9,
    'xtick.labelsize': 8,
    'ytick.labelsize': 8,
    'axes.linewidth': 0.7,
    'figure.dpi': 180,
    'savefig.dpi': 300,
    'savefig.bbox': 'tight',
    'pdf.fonttype': 42,
})


def finish(fig, name: str):
    fig.savefig(OUT / name, facecolor='white')
    plt.close(fig)


def model_figure():
    fig, ax = plt.subplots(figsize=(7.2, 2.45))
    ax.set_xlim(0, 12)
    ax.set_ylim(0, 4)
    ax.axis('off')

    sources = [
        (0.25, 2.75, '复用证据 R(p)', '过滤扫描后的 K 距离'),
        (0.25, 1.65, '结构先验 S(p)', '内部节点与树深度'),
        (0.25, 0.55, '写回损失 W(p)', '脏页与小写聚合空间'),
    ]
    for x, y, title, desc in sources:
        ax.add_patch(Rectangle((x, y), 2.8, 0.78, facecolor='white', edgecolor='black', linewidth=0.8))
        ax.text(x + 0.12, y + 0.51, title, fontsize=9.2, fontweight='bold', va='center')
        ax.text(x + 0.12, y + 0.20, desc, fontsize=7.3, va='center', color='#444444')
        ax.add_patch(FancyArrowPatch((x + 2.8, y + 0.39), (4.05, 2.0),
                                     arrowstyle='-|>', mutation_scale=9,
                                     linewidth=0.8, color='black'))

    ax.add_patch(Rectangle((4.08, 1.07), 4.65, 1.86, facecolor='white', edgecolor='black', linewidth=0.9))
    ax.text(6.405, 2.60, '联合淘汰损失', ha='center', fontsize=10, fontweight='bold')
    ax.text(6.405, 2.18, r'$Q(p)=1-(1-R)(1-0.65S)$', ha='center', fontsize=9.2)
    ax.text(6.405, 1.80, r'$L(p)=c_rQ(p)+c_wW(p)$', ha='center', fontsize=9.2)
    ax.text(6.405, 1.38, '读写代价由目标介质标定；证据项可独立消融',
            ha='center', fontsize=7.0, color='#444444')

    ax.add_patch(FancyArrowPatch((8.75, 2.0), (9.55, 2.0),
                                 arrowstyle='-|>', mutation_scale=10,
                                 linewidth=0.9, color='black'))
    ax.add_patch(Rectangle((9.6, 1.42), 2.0, 1.16, facecolor='white', edgecolor='black', linewidth=0.9))
    ax.text(10.6, 2.15, '选择最小 L(p)', ha='center', fontsize=9.5, fontweight='bold')
    ax.text(10.6, 1.76, '的未固定页', ha='center', fontsize=8.2)
    finish(fig, 'sacr_model.png')


def cost_comparison():
    df = pd.read_csv(DATA / 'sacr_ablation.csv')
    mean = df.groupby(['Workload', 'Policy'], as_index=False).mean(numeric_only=True)
    workloads = ['scan-heavy', 'balanced', 'update-heavy']
    workload_cn = ['扫描偏重', '均衡', '更新偏重']
    policies = ['LRU-K', 'Semantic-LRU-K', 'SACR-RS', 'SACR-RSW']
    colors = ['#E4E4E4', '#BDBDBD', '#888888', '#333333']

    fig, axes = plt.subplots(1, 2, figsize=(7.2, 2.85), gridspec_kw={'width_ratios': [1.28, 1]})
    ax = axes[0]
    x = np.arange(len(workloads))
    width = 0.19
    for j, (policy, color) in enumerate(zip(policies, colors)):
        vals = []
        for workload in workloads:
            row = mean[(mean.Workload == workload) & (mean.Policy == policy)].iloc[0]
            vals.append(row.WeightedIOCost / 1000.0)
        ax.bar(x + (j - 1.5) * width, vals, width=width, color=color,
               edgecolor='black', linewidth=0.55, label=policy)
    ax.set_xticks(x, workload_cn)
    ax.set_ylabel('加权 I/O 损失（千页）')
    ax.set_title('(a) 读写代价比 $c_w/c_r=4$')
    ax.grid(axis='y', color='#D0D0D0', linewidth=0.5)
    ax.legend(frameon=False, fontsize=6.9, ncol=2, loc='upper right')

    ax = axes[1]
    update = mean[mean.Workload == 'update-heavy'].set_index('Policy')
    chosen = ['Semantic-LRU-K', 'SACR-RS', 'SACR-RSW']
    misses = [update.loc[p, 'Misses'] / 1000.0 for p in chosen]
    writes = [4 * update.loc[p, 'DirtyFlushes'] / 1000.0 for p in chosen]
    labels = ['S-LRU-K', 'SACR-RS', 'SACR-RSW']
    ax.bar(labels, misses, color='#D9D9D9', edgecolor='black', linewidth=0.6, label='缺页读')
    ax.bar(labels, writes, bottom=misses, color='#555555', edgecolor='black', linewidth=0.6,
           label='$4\\times$写回')
    ax.set_ylabel('加权 I/O 损失（千页）')
    ax.set_title('(b) 更新偏重负载的代价构成')
    ax.grid(axis='y', color='#D0D0D0', linewidth=0.5)
    ax.legend(frameon=False, fontsize=7.2, loc='upper center',
              bbox_to_anchor=(0.5, -0.17), ncol=3)
    fig.tight_layout(w_pad=1.8)
    finish(fig, 'sacr_cost_comparison.png')


def ablation_and_sensitivity():
    df = pd.read_csv(DATA / 'sacr_ablation.csv')
    mean = df.groupby(['Workload', 'Policy'], as_index=False).mean(numeric_only=True)
    workloads = ['scan-heavy', 'balanced', 'update-heavy']
    workload_cn = ['扫描偏重', '均衡', '更新偏重']
    policies = ['SACR-R', 'SACR-RS', 'SACR-RSW']
    colors = ['#D9D9D9', '#888888', '#333333']

    fig, axes = plt.subplots(1, 2, figsize=(7.2, 2.85))
    ax = axes[0]
    x = np.arange(len(workloads))
    width = 0.23
    for j, (policy, color) in enumerate(zip(policies, colors)):
        vals = []
        for workload in workloads:
            base = mean[(mean.Workload == workload) & (mean.Policy == 'SACR-R')].WeightedIOCost.iloc[0]
            value = mean[(mean.Workload == workload) & (mean.Policy == policy)].WeightedIOCost.iloc[0]
            vals.append(value / base * 100.0)
        ax.bar(x + (j - 1) * width, vals, width=width, color=color,
               edgecolor='black', linewidth=0.55, label=policy)
    ax.axhline(100, color='black', linewidth=0.7)
    ax.set_ylim(80, 102)
    ax.set_xticks(x, workload_cn)
    ax.set_ylabel('相对加权损失（SACR-R=100）')
    ax.set_title('(a) 证据项消融')
    ax.legend(frameon=False, fontsize=6.9, loc='upper center',
              bbox_to_anchor=(0.5, -0.16), ncol=3)
    ax.grid(axis='y', color='#D0D0D0', linewidth=0.5)

    sens = pd.read_csv(DATA / 'sacr_cost_sensitivity.csv')
    sm = sens.groupby(['WriteCost', 'Policy'], as_index=False).mean(numeric_only=True)
    ax = axes[1]
    for policy, style in [('SACR-RS', '--'), ('SACR-RSW', '-')]:
        part = sm[sm.Policy == policy]
        ax.plot(part.WriteCost, part.WeightedIOCost / 1000.0, marker='o',
                color='black', linestyle=style, linewidth=1.1, markersize=3.5, label=policy)
    ax.axvline(3.2, color='#777777', linewidth=0.8, linestyle=':')
    ax.text(3.22, 17.0, '交叉点约 3.2', fontsize=7.3, rotation=90, va='bottom', color='#555555')
    ax.set_xscale('log', base=2)
    ax.set_xticks([0.25, 0.5, 1, 2, 4], labels=['0.25', '0.5', '1', '2', '4'])
    ax.set_xlabel('写/读代价比 $c_w/c_r$')
    ax.set_ylabel('加权 I/O 损失（千页）')
    ax.set_title('(b) 代价非对称性的相变边界')
    ax.legend(frameon=False, fontsize=7.2)
    ax.grid(color='#D0D0D0', linewidth=0.5)
    fig.tight_layout(w_pad=2.0)
    finish(fig, 'sacr_ablation_sensitivity.png')


if __name__ == '__main__':
    model_figure()
    cost_comparison()
    ablation_and_sensitivity()
    print(OUT)
