"""times the renderer with/without the BVH as the scene gets bigger, and with 1 vs all threads

python bench/benchmark.py   (after building into ./build)
"""
import csv
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "build" / "pathtracer"
COLS = ["scene", "objects", "bvh", "threads", "pixels", "spp", "seconds", "rays"]


def run(*args):
    out = subprocess.run([str(EXE), "--quiet", "--out", "/tmp/bench.png", *map(str, args)],
                         capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
    row = dict(zip(COLS, out.split(",")))
    row["mrays_per_s"] = round(int(row["rays"]) / float(row["seconds"]) / 1e6, 2)
    return row


rows = []
# BVH vs brute force as object count grows (single thread so it's a fair comparison)
for grid in [2, 4, 7, 11, 16]:
    for bvh in [True, False]:
        args = ["--scene", "spheres", "--grid", grid, "--width", 160, "--height", 90, "--spp", 8, "--threads", 1]
        if not bvh:
            args.append("--no-bvh")
        r = run(*args)
        rows.append(r)
        print(f"{r['objects']:>5} objects  bvh={r['bvh']}  {float(r['seconds']):7.2f}s  {r['mrays_per_s']} Mrays/s", flush=True)

# thread scaling
for t in [1, 2]:
    r = run("--scene", "spheres", "--width", 320, "--height", 180, "--spp", 16, "--threads", t)
    rows.append(r)
    print(f"threads={t}  {float(r['seconds']):.2f}s  {r['mrays_per_s']} Mrays/s", flush=True)

with open(ROOT / "bench" / "results.csv", "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=COLS + ["mrays_per_s"])
    w.writeheader()
    w.writerows(rows)
