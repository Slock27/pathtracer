"""chart for the readme: render time vs object count, with and without the BVH"""
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
rows = list(csv.DictReader(open(ROOT / "bench" / "results.csv")))
rows = [r for r in rows if r["threads"] == "1" and r["pixels"] == str(160 * 90)]
BG, FG, GRID = "#0d111a", "#c9d1d9", "#2a3142"

fig, ax = plt.subplots(figsize=(7, 4), facecolor=BG)
ax.set_facecolor(BG)
for bvh, color, label in [("0", "#f0a04b", "brute force (check every object)"), ("1", "#4cc9f0", "BVH")]:
    pts = sorted((int(r["objects"]), float(r["seconds"])) for r in rows if r["bvh"] == bvh)
    xs, ys = zip(*pts)
    ax.plot(xs, ys, "o-", color=color, lw=2, label=label)
    ax.annotate(f"{ys[-1]:.2f}s", (xs[-1], ys[-1]), textcoords="offset points", xytext=(-10, 8), color=color, ha="right")
ax.set_xlabel("objects in scene", color=FG)
ax.set_ylabel("render time (s), 160x90, 8 spp, 1 thread", color=FG)
ax.tick_params(colors=FG)
ax.grid(color=GRID, lw=0.8)
ax.spines[["top", "right"]].set_visible(False)
ax.spines[["left", "bottom"]].set_color(GRID)
leg = ax.legend(frameon=False, loc="upper left")
for t in leg.get_texts():
    t.set_color(FG)
fig.tight_layout()
fig.savefig(ROOT / "bench" / "bvh_speedup.png", dpi=150, facecolor=BG)
print("saved bench/bvh_speedup.png")
