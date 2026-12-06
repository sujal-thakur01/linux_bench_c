#!/usr/bin/env python3
import csv
import os
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


NON_MEMCPY_TESTS = [
    "fn_call",
    "syscall_getpid",
    "thread_create_join",
    "fork_wait",
    "pipe_roundtrip_1cpu",
    "pipe_roundtrip_2cpu",
    "mutex_uncontended",
    "mutex_contended_2threads",
    "mutex_contended_4threads",
]

MEMCPY_TESTS = [
    ("memcpy_4KB", 4 * 1024, "4 KB"),
    ("memcpy_16KB", 16 * 1024, "16 KB"),
    ("memcpy_64KB", 64 * 1024, "64 KB"),
    ("memcpy_256KB", 256 * 1024, "256 KB"),
    ("memcpy_1MB", 1024 * 1024, "1 MB"),
    ("memcpy_4MB", 4 * 1024 * 1024, "4 MB"),
    ("memcpy_16MB", 16 * 1024 * 1024, "16 MB"),
    ("memcpy_64MB", 64 * 1024 * 1024, "64 MB"),
]


def load_results(csv_path: Path) -> dict[str, float]:
    if not csv_path.exists():
        print(f"Error: missing CSV file: {csv_path}", file=sys.stderr)
        sys.exit(1)

    results: dict[str, float] = {}
    with csv_path.open(newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            name = row["test"].strip()
            results[name] = float(row["median_ns"])

    expected = NON_MEMCPY_TESTS + [name for name, _, _ in MEMCPY_TESTS]
    missing = [name for name in expected if name not in results]
    if missing:
        print(f"Error: missing expected test rows: {', '.join(missing)}", file=sys.stderr)
        sys.exit(1)

    return results


def format_latency(ns: float) -> str:
    if ns >= 1000.0:
        return f"{ns / 1000.0:.2f} us"
    return f"{ns:.2f} ns"


def make_overview_chart(results: dict[str, float], out_path: Path) -> None:
    items = sorted(
        [(name, results[name]) for name in NON_MEMCPY_TESTS],
        key=lambda x: x[1],
    )
    names = [item[0] for item in items]
    medians = [item[1] for item in items]

    fig, ax = plt.subplots(figsize=(10, 5.8), dpi=150)
    y_pos = list(range(len(names)))
    ax.barh(y_pos, medians, height=0.6, color="#2b6cb0")
    ax.set_yticks(y_pos)
    ax.set_yticklabels(names, fontsize=11)
    ax.invert_yaxis()

    ax.set_xscale("log")
    min_val = min(medians)
    max_val = max(medians)
    ax.set_xlim(min_val * 0.5, max_val * 6.0)

    for idx, val in enumerate(medians):
        ax.text(
            val * 1.18,
            idx,
            format_latency(val),
            va="center",
            ha="left",
            fontsize=11,
        )

    ax.set_xlabel("Median time per operation (ns, log scale)", fontsize=12)
    ax.set_title("Linux Benchmark Overview (Fastest to Slowest)", fontsize=14, pad=12)
    ax.tick_params(axis="x", labelsize=11)
    ax.grid(axis="x", linestyle="--", alpha=0.35)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)

    fig.tight_layout()
    fig.savefig(out_path)
    plt.close(fig)


def make_memcpy_chart(results: dict[str, float], out_path: Path) -> None:
    sizes = [size for _, size, _ in MEMCPY_TESTS]
    labels = [label for _, _, label in MEMCPY_TESTS]
    gbps = [size / results[name] for name, size, _ in MEMCPY_TESTS]

    fig, ax = plt.subplots(figsize=(9.5, 5.4), dpi=150)
    ax.plot(sizes, gbps, marker="o", linewidth=2.5, markersize=8, color="#2f855a")

    ax.set_xscale("log")
    ax.set_xticks(sizes)
    ax.set_xticklabels(labels, fontsize=11)
    ax.minorticks_off()

    max_gbps = max(gbps)
    ax.set_ylim(0, max_gbps * 1.18)

    for x_val, y_val in zip(sizes, gbps):
        ax.annotate(
            f"{y_val:.1f}",
            (x_val, y_val),
            textcoords="offset points",
            xytext=(0, 10),
            ha="center",
            fontsize=11,
        )

    ax.set_xlabel("Copy Size", fontsize=12)
    ax.set_ylabel("Throughput (GB/s)", fontsize=12)
    ax.set_title("memcpy Throughput vs. Copy Size", fontsize=14, pad=12)
    ax.tick_params(axis="y", labelsize=11)
    ax.grid(axis="y", linestyle="--", alpha=0.35)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)

    fig.tight_layout()
    fig.savefig(out_path)
    plt.close(fig)


def main() -> None:
    repo_root = Path(__file__).resolve().parent.parent
    csv_path = repo_root / "docs" / "sample_results.csv"
    images_dir = repo_root / "docs" / "images"
    os.makedirs(images_dir, exist_ok=True)

    results = load_results(csv_path)
    print(f"Verified all {len(NON_MEMCPY_TESTS) + len(MEMCPY_TESTS)} expected tests in {csv_path}")

    overview_path = images_dir / "overview.png"
    memcpy_path = images_dir / "memcpy_cache.png"

    make_overview_chart(results, overview_path)
    make_memcpy_chart(results, memcpy_path)

    print(f"Saved {overview_path}")
    print(f"Saved {memcpy_path}")


if __name__ == "__main__":
    main()
