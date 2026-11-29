#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Game-SACR: 基于双矩阵博弈与在线遗憾最小化的 SACR 自适应混合策略仿真实验
数据来源：项目实测 data/sacr_cost_sensitivity.csv (update-heavy, 24 frames, 3 runs)
"""

import os
import csv
from collections import defaultdict
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CSV_PATH = os.path.join(_ROOT, "data", "sacr_cost_sensitivity.csv")
OUT_DIR = os.path.join(_ROOT, "result", "paper_figures")
FIG_PATH = os.path.join(OUT_DIR, "图9_Game_SACR博弈混合策略与遗憾界对比.png")

costs_by_key = defaultdict(list)
with open(CSV_PATH, "r", encoding="utf-8") as f:
    reader = csv.DictReader(f)
    for row in reader:
        pol = row["Policy"].strip()
        wc = float(row["WriteCost"])
        wio = float(row["WeightedIOCost"])
        costs_by_key[(pol, wc)].append(wio)

ratios = sorted({wc for (_, wc) in costs_by_key.keys()})
rs_means = np.array([np.mean(costs_by_key[("SACR-RS", r)]) for r in ratios])
rsw_means = np.array([np.mean(costs_by_key[("SACR-RSW", r)]) for r in ratios])
oracle_means = np.minimum(rs_means, rsw_means)

regret_rs = (rs_means - oracle_means) / oracle_means * 100.0
regret_rsw = (rsw_means - oracle_means) / oracle_means * 100.0

max_reg_rsw = float(np.max(regret_rsw))
max_reg_rs = float(np.max(regret_rs))

p_rs_star = max_reg_rsw / (max_reg_rsw + max_reg_rs)
p_rsw_star = 1.0 - p_rs_star

nash_means = p_rs_star * rs_means + p_rsw_star * rsw_means
regret_nash = (nash_means - oracle_means) / oracle_means * 100.0
nash_worst_regret = float(np.max(regret_nash))

eps_old_bound = nash_worst_regret + (1.0 / 3.0) * (max_reg_rsw - nash_worst_regret)
eps_new_bound = nash_worst_regret + (1.0 / 5.0) * (max_reg_rsw - nash_worst_regret)

schedule = [(0.5, 100), (4.0, 100), (0.5, 100), (2.0, 100), (4.0, 100)]
regime_seq = []
for r_val, length in schedule:
    regime_seq.extend([r_val] * length)
T = len(regime_seq)

ratio_to_idx = {r: i for i, r in enumerate(ratios)}
eta = 0.35
decay = 0.92
weights = np.array([0.5, 0.5], dtype=float)
cum_regret_rs, cum_regret_rsw, cum_regret_nash, cum_regret_mwu = [], [], [], []
acc_rs = acc_rsw = acc_nash = acc_mwu = acc_oracle = 0.0

for r_val in regime_seq:
    idx = ratio_to_idx[r_val]
    c_rs, c_rsw, c_opt = rs_means[idx], rsw_means[idx], oracle_means[idx]
    probs = weights / np.sum(weights)
    c_mwu = probs[0] * c_rs + probs[1] * c_rsw
    c_nash = nash_means[idx]

    acc_rs += c_rs
    acc_rsw += c_rsw
    acc_nash += c_nash
    acc_mwu += c_mwu
    acc_oracle += c_opt

    cum_regret_rs.append((acc_rs - acc_oracle) / acc_oracle * 100.0)
    cum_regret_rsw.append((acc_rsw - acc_oracle) / acc_oracle * 100.0)
    cum_regret_nash.append((acc_nash - acc_oracle) / acc_oracle * 100.0)
    cum_regret_mwu.append((acc_mwu - acc_oracle) / acc_oracle * 100.0)

    l_rs = (c_rs - c_opt) / (max(c_rs, c_rsw) - c_opt + 1e-9)
    l_rsw = (c_rsw - c_opt) / (max(c_rs, c_rsw) - c_opt + 1e-9)
    weights = (weights ** decay) * np.exp(-eta * np.array([l_rs, l_rsw]))
    weights = weights / np.sum(weights)
    weights = 0.96 * weights + 0.04 * np.array([0.5, 0.5])

plt.rcParams["font.sans-serif"] = ["Noto Sans CJK JP", "DejaVu Sans", "SimHei"]
plt.rcParams["axes.unicode_minus"] = False
plt.rcParams["axes.edgecolor"] = "#222222"
plt.rcParams["axes.linewidth"] = 1.0

fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.2, 4.7), dpi=300)
fig.patch.set_facecolor("white")

x_pos = np.arange(len(ratios))
width = 0.25

ax1.bar(x_pos - width, regret_rs, width, label="SACR-RS",
        color="#4C72B0", edgecolor="#1F1F1F", linewidth=0.8)
ax1.bar(x_pos, regret_rsw, width, label="SACR-RSW",
        color="#DD8452", edgecolor="#1F1F1F", linewidth=0.8, hatch="//")
ax1.bar(x_pos + width, regret_nash, width, label=f"Game-SACR (Nash: {p_rs_star:.2f}/{p_rsw_star:.2f})",
        color="#55A868", edgecolor="#1F1F1F", linewidth=0.8, hatch="..")

ax1.axhline(eps_old_bound, color="#C44E52", linestyle="--", linewidth=1.1,
            label=f"1/3-近似均衡上界 ({eps_old_bound:.1f}%)")
ax1.axhline(eps_new_bound, color="#8172B3", linestyle="-.", linewidth=1.2,
            label=f"1/5-近似均衡上界 ({eps_new_bound:.1f}%)")

ax1.annotate("退化谷 +66.9%", xy=(1, regret_rsw[1]), xytext=(1.35, 62.5),
             fontsize=8.5, fontweight="bold", color="#9E2A2B",
             bbox=dict(boxstyle="round,pad=0.2", fc="white", ec="none", alpha=0.85),
             arrowprops=dict(arrowstyle="->", color="#9E2A2B", lw=0.9))
ax1.annotate(f"Nash 最坏仅 +{nash_worst_regret:.1f}%", xy=(1 + width, regret_nash[1]),
             xytext=(2.52, 36.5), fontsize=8.5, fontweight="bold", color="#1E6B3A",
             bbox=dict(boxstyle="round,pad=0.22", fc="white", ec="#1E6B3A", lw=0.6, alpha=0.95),
             arrowprops=dict(arrowstyle="->", color="#1E6B3A", lw=1.0, connectionstyle="arc3,rad=-0.12"))

ax1.set_xticks(x_pos)
ax1.set_xticklabels([f"{r:g}" for r in ratios], fontsize=9.5)
ax1.set_xlabel("写/读代价权重比 ($c_w / c_r$)", fontsize=10.5)
ax1.set_ylabel("相对事后最优策略的遗憾 (%)", fontsize=10.5)
ax1.set_title("(a) 静态代价敏感区间内的相对遗憾与近似均衡界", fontsize=11, fontweight="bold", pad=10)
ax1.set_ylim(0, 76)
ax1.tick_params(direction="in", top=True, right=True)
ax1.grid(axis="y", linestyle=":", linewidth=0.6, alpha=0.6)
ax1.legend(loc="upper right", fontsize=7.8, frameon=True, edgecolor="#CCCCCC", facecolor="white")

epochs = np.arange(1, T + 1)
ax2.plot(epochs, cum_regret_rsw, color="#DD8452", linestyle="--", linewidth=1.6,
         label=f"SACR-RSW (终值 {cum_regret_rsw[-1]:.1f}%)")
ax2.plot(epochs, cum_regret_rs, color="#4C72B0", linestyle="-.", linewidth=1.6,
         label=f"SACR-RS (终值 {cum_regret_rs[-1]:.1f}%)")
ax2.plot(epochs, cum_regret_nash, color="#55A868", linestyle=":", linewidth=1.8,
         label=f"Game-SACR 静态Nash (终值 {cum_regret_nash[-1]:.1f}%)")
ax2.plot(epochs, cum_regret_mwu, color="#1F1F1F", linestyle="-", linewidth=2.0,
         label=f"Game-SACR 在线MWU (终值 {cum_regret_mwu[-1]:.1f}%)")

stage_bounds = [0, 100, 200, 300, 400, 500]
stage_labels = ["r=0.5", "r=4.0", "r=0.5", "r=2.0", "r=4.0"]
for i in range(5):
    if i % 2 == 1:
        ax2.axvspan(stage_bounds[i], stage_bounds[i + 1], color="#F2F2F2", alpha=0.7, zorder=0)
    if i > 0:
        ax2.axvline(stage_bounds[i], color="#888888", linestyle=":", linewidth=0.8)
    ax2.text((stage_bounds[i] + stage_bounds[i + 1]) / 2, 71.0, stage_labels[i],
             ha="center", va="top", fontsize=8.2, color="#444444", fontweight="bold")

ax2.set_xlim(1, T)
ax2.set_ylim(0, 75)
ax2.set_xlabel("时间步 / 工作负载演化轮次 (Epoch)", fontsize=10.5)
ax2.set_ylabel("累计相对遗憾 (%)", fontsize=10.5)
ax2.set_title("(b) 非平稳写代价漂移下的在线博弈自适应收敛", fontsize=11, fontweight="bold", pad=10)
ax2.tick_params(direction="in", top=True, right=True)
ax2.grid(axis="y", linestyle=":", linewidth=0.6, alpha=0.6)
ax2.legend(loc="center right", fontsize=8.0, frameon=True, edgecolor="#CCCCCC", facecolor="white")

plt.tight_layout(pad=1.5)
plt.savefig(FIG_PATH, dpi=300, bbox_inches="tight")
print("Regenerated clean Figure 9.")
