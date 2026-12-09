"""Построение графиков по результатам бенчмарка.

Читает bench/results/benchmark_results.csv, сохраняет PNG в docs/charts/.
Запуск: python3 bench/plot_results.py
"""

from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

ROOT = Path(__file__).resolve().parent.parent
CSV = ROOT / "bench" / "results" / "benchmark_results.csv"
OUT = ROOT / "docs" / "charts"
OUT.mkdir(parents=True, exist_ok=True)

plt.rcParams.update({
    "font.family": "DejaVu Sans",
    "font.size": 10,
    "axes.grid": True,
    "grid.alpha": 0.3,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "figure.dpi": 160,
})

COLORS = {
    "Linear": "#c0392b",
    "Binary": "#1f6feb",
    "QuickSort": "#1f6feb",
    "InsertionSort": "#c0392b",
    "MergeSort": "#1a7f37",
    "BST original": "#c0392b",
    "BST patched": "#1a7f37",
}
MARKERS = {
    "Linear": "o", "Binary": "s",
    "QuickSort": "o", "InsertionSort": "^", "MergeSort": "D",
    "BST original": "^", "BST patched": "D",
}

FIELD_TITLES = {
    "priority": "приоритету",
    "name": "названию",
    "deadline": "сроку выполнения",
}
PATTERN_TITLES = {
    "random": "случайные данные",
    "sorted": "уже отсортированные данные",
    "reversed": "обратный порядок",
}


def style(ax, title, xlabel="Количество задач n", ylabel="Среднее время, мкс"):
    ax.set_title(title, fontsize=11)
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.grid(True, which="both", alpha=0.25)
    ax.legend(fontsize=9, frameon=False)


def save(fig, name):
    path = OUT / name
    fig.tight_layout()
    fig.savefig(path)
    plt.close(fig)
    print("saved", path)


def plot_search(df):
    search = df[df["Category"] == "Search"]

    for algorithm in ["Linear", "Binary"]:
        subset = search[search["Algorithm"] == algorithm]
        fig, ax = plt.subplots(figsize=(6.4, 4.2))
        for pattern in ["first", "middle", "last", "missing"]:
            data = subset[subset["Pattern"] == pattern].sort_values("Size")
            ax.plot(data["Size"], data["AverageTime_us"], marker="o", markersize=4,
                    label={
                        "first": "в начале",
                        "middle": "в середине",
                        "last": "в конце",
                        "missing": "отсутствует",
                    }[pattern])
        style(ax, f"{algorithm} поиск по названию")
        save(fig, f"search_{algorithm.lower()}.png")

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    for algorithm in ["Linear", "Binary"]:
        data = (search[search["Algorithm"] == algorithm]
                .groupby("Size")["AverageTime_us"].mean().reset_index())
        ax.plot(data["Size"], data["AverageTime_us"], marker=MARKERS[algorithm],
                color=COLORS[algorithm], label=algorithm)
    style(ax, "Линейный и бинарный поиск: среднее по четырём запросам")
    save(fig, "search_compare.png")


def plot_sorting(df):
    sorting = df[df["Category"] == "Sorting"]

    for field in ["priority", "name", "deadline"]:
        for pattern in ["random", "sorted", "reversed"]:
            subset = sorting[(sorting["Field"] == field) & (sorting["Pattern"] == pattern)]
            fig, ax = plt.subplots(figsize=(6.4, 4.2))
            for algorithm in ["QuickSort", "InsertionSort", "MergeSort"]:
                data = subset[subset["Algorithm"] == algorithm].sort_values("N")
                ax.plot(data["Size"], data["AverageTime_us"], marker=MARKERS[algorithm],
                        color=COLORS[algorithm], label=algorithm)
            style(ax, f"Сортировка по {FIELD_TITLES[field]}: {PATTERN_TITLES[pattern]}")
            save(fig, f"sort_{field}_{pattern}.png")


def plot_topn(df):
    build = df[df["Category"] == "TopN_BST_build"]
    full = df[df["Category"] == "TopN_FullSort"]

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    data = full[full["N"] == 10].sort_values("Size")
    ax.plot(data["Size"], data["AverageTime_us"], marker="s", color="#1f6feb",
            label="полная сортировка")
    for algorithm in ["BST original", "BST patched"]:
        data = build[(build["N"] == 10) & (build["Algorithm"] == algorithm)].sort_values("Size")
        ax.plot(data["Size"], data["AverageTime_us"], marker=MARKERS[algorithm],
                color=COLORS[algorithm], label=f"BST: {algorithm.split()[1]}")
    style(ax, "Top-10: построение очереди приоритетов")
    save(fig, "topn_build.png")

    query_bst = df[df["Category"] == "TopN_BST_query"]
    query_sort = df[df["Category"] == "TopN_sort_query"]

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    for n, marker in [(1, "o"), (10, "s"), (100, "^"), (1000, "D")]:
        data = query_bst[query_bst["N"] == n].sort_values("Size")
        if data.empty:
            continue
        ax.plot(data["Size"], data["AverageTime_us"], marker=marker,
                label=f"BST, N={n}")
    data = query_sort[query_sort["N"] == 10].sort_values("Size")
    ax.plot(data["Size"], data["AverageTime_us"], marker="x", linestyle="--",
            color="#8b5cf6", label="сортировка, N=10")
    style(ax, "Top-N по готовой структуре: время одного запроса")
    save(fig, "topn_query.png")

    fig, ax = plt.subplots(figsize=(6.4, 4.2))
    sizes = sorted(build["Size"].unique())
    width = 0.26
    positions = range(len(sizes))
    for offset, algorithm in [(-width, "BST original"), (0, "BST patched")]:
        values = [build[(build["Size"] == n) & (build["N"] == 10) &
                        (build["Algorithm"] == algorithm)]["AverageTime_us"].mean()
                  for n in sizes]
        ax.bar([p + offset for p in positions], values, width=width,
               label=algorithm, color=COLORS[algorithm], alpha=0.85)
    values = [full[(full["Size"] == n) & (full["N"] == 10)]["AverageTime_us"].mean()
              for n in sizes]
    ax.bar([p + width for p in positions], values, width=width,
           label="полная сортировка", color="#1f6feb", alpha=0.85)
    ax.set_xticks(list(positions))
    ax.set_xticklabels([str(s) for s in sizes])
    ax.set_ylabel("Время, мкс")
    ax.set_xlabel("Количество задач n")
    ax.set_yscale("log")
    ax.set_title("Top-10: три способа на разных объёмах", fontsize=11)
    ax.grid(True, axis="y", alpha=0.3)
    ax.legend(fontsize=9, frameon=False)
    save(fig, "topn_bars.png")


def main():
    df = pd.read_csv(CSV)
    plot_search(df)
    plot_sorting(df)
    plot_topn(df)


if __name__ == "__main__":
    main()
