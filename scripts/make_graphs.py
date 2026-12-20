#!/usr/bin/env python3
"""Part 5: draw the report graphs from results/results.csv.

Usage: python3 scripts/make_graphs.py [results_csv] [out_dir]
Needs matplotlib. Writes PNGs into out_dir (default: results/).
"""
import csv
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CSV = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "results", "results.csv")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "results")

POLICIES = ["lru", "clock", "lru2", "arc"]
LABEL = {"lru": "LRU", "clock": "Clock", "lru2": "LRU-2", "arc": "ARC"}
# Fixed categorical order: one colour per policy in every graph.
COLOR = {"lru": "#257de0", "clock": "#f47230", "lru2": "#00b894", "arc": "#f2a600"}
TEXT, MUTED, GRID = "#191919", "#666666", "#e6e6e6"

plt.rcParams.update({
    "font.size": 9, "axes.edgecolor": MUTED, "axes.labelcolor": TEXT,
    "xtick.color": MUTED, "ytick.color": MUTED, "text.color": TEXT,
    "axes.spines.top": False, "axes.spines.right": False,
})

rows = list(csv.DictReader(open(CSV)))


def get(workload, index, policy, frames):
    for r in rows:
        if (r["workload"], r["index"], r["policy"], r["frames"]) == (workload, index, policy, str(frames)):
            return r
    raise KeyError((workload, index, policy, frames))


def grouped(ax, groups, value, fmt, ymax=None):
    """groups: list of (label, workload, index). One bar per policy in each group."""
    n = len(POLICIES)
    width = 0.8 / n
    for i, p in enumerate(POLICIES):
        xs = [g + (i - (n - 1) / 2) * width for g in range(len(groups))]
        vals = [value(w, idx, p) for _, w, idx in groups]
        bars = ax.bar(xs, vals, width * 0.9, color=COLOR[p], label=LABEL[p], zorder=2)
        for b, v in zip(bars, vals):
            ax.text(b.get_x() + b.get_width() / 2, b.get_height(), fmt(v),
                    ha="center", va="bottom", fontsize=6.5, color=TEXT)
    ax.set_xticks(range(len(groups)))
    ax.set_xticklabels([g[0] for g in groups])
    ax.grid(axis="y", color=GRID, zorder=0)
    if ymax:
        ax.set_ylim(0, ymax)


def hit_ratio_figure(groups, name, title):
    fig, axes = plt.subplots(1, 2, figsize=(9, 3.2), sharey=True)
    for ax, f in zip(axes, (32, 128)):
        grouped(ax, groups, lambda w, i, p: float(get(w, i, p, f)["hit_ratio"]),
                lambda v: f"{v:.2f}", ymax=1.0)
        ax.set_title(f"{f} frames", fontsize=9.5)
    axes[0].set_ylabel("Hit ratio")
    axes[1].legend(frameon=False, ncol=4, loc="upper right", fontsize=8)
    fig.suptitle(title, fontsize=10.5, x=0.01, ha="left")
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, name), dpi=200)
    plt.close(fig)


hit_ratio_figure([("zipf_reads", "zipf_reads", "-"), ("scan_pollution", "scan_pollution", "-"),
                  ("mixed", "mixed", "-")],
                 "fig1_trace_hit_ratio.png", "Figure 1. Hit ratio by policy on the buffer-pool traces")
hit_ratio_figure([("idx_point\nhash", "idx_point", "hash"), ("idx_point\nB+tree", "idx_point", "btree"),
                  ("idx_range\nB+tree", "idx_range", "btree")],
                 "fig2_index_hit_ratio.png", "Figure 2. Hit ratio by policy on the index workloads")

# Figure 3: hash against B+tree on idx_point, in page misses (pages read from "disk").
fig, axes = plt.subplots(1, 2, figsize=(9, 3.2), sharey=True)
for ax, f in zip(axes, (32, 128)):
    grouped(ax, [("hash", "idx_point", "hash"), ("B+tree", "idx_point", "btree")],
            lambda w, i, p: int(get(w, i, p, f)["misses"]), lambda v: f"{v:,}")
    ax.set_title(f"{f} frames", fontsize=9.5)
axes[0].set_ylabel("Misses (page loads)")
axes[1].legend(frameon=False, ncol=4, loc="upper right", fontsize=8)
fig.suptitle("Figure 3. Hash against B+tree on idx_point: misses for the same 6,000 operations",
             fontsize=10.5, x=0.01, ha="left")
fig.tight_layout()
fig.savefig(os.path.join(OUT, "fig3_hash_vs_btree.png"), dpi=200)
plt.close(fig)
print("wrote 3 graphs to", OUT)
