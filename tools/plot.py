#!/usr/bin/env python3
"""Plot docs/results.csv (guardian column shown as line style in the labels)."""
import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

with open("docs/results.csv") as fh:
    rows = [r for r in csv.DictReader(fh.read().split("\n\n")[0].splitlines())]
names = list(dict.fromkeys(r["scenario"] for r in rows))
configs = [("event", "off"), ("event", "on"), ("time", "off"), ("time", "on")]
metrics = [("deadline_misses", "Deadline misses"), ("cmd_age_max_ms", "Max command age (ms)")]
fig, axes = plt.subplots(2, 1, figsize=(10, 8), sharex=True)
for ax, (key, title) in zip(axes, metrics):
    for i, (mode, guard) in enumerate(configs):
        vals = [float(r[key]) for n in names for r in rows
                if (r["scenario"], r["mode"], r["guardian"]) == (n, mode, guard)]
        ax.bar([x + (i - 1.5) * 0.2 for x in range(len(names))], vals, 0.2,
               label=f"{mode}-triggered, guardian {guard}")
    ax.set_title(title)
    ax.grid(axis="y", alpha=0.3)
axes[0].legend(fontsize=8)
axes[1].set_xticks(range(len(names)), names, rotation=20)
fig.tight_layout()
fig.savefig("docs/comparison.png", dpi=130)
