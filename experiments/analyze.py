"""Summarize raw.csv as tables and charts. Use `make results` to run it.

The analysis follows the plan in experiments/README.md. It only reads raw.csv and
environment.json, so running it again gives the same tables.
"""
import argparse
import csv
import json
from pathlib import Path
import statistics
import sys

from run import COLUMNS
import workloads

PLANNED_RUNS = 10
MINIMUM_RUNS = 5  # required by the assignment
MATPLOTLIB = (3, 7)  # first version that can place a legend outside the axes
INPUTS = ["raw.csv", "environment.json"]
OUTPUTS = ["summary.csv", "summary.md", "experiment-a.png", "experiment-b.png", "variation.png"]
SETUP = ["commit", "processor", "system", "machine", "compiler", "flags"]
STAGES = [("Lexing", "lex_ns", "front_repeats"), ("Parsing", "parse_ns", "front_repeats"),
          ("Execution", "execute_ns", "execute_repeats")]
EXPERIMENTS = {"A": ("source size", "Assignments"), "B": ("loop workload", "Loop iterations")}
SUMMARY = ["experiment", "size", "stage", "runs", "median_ns", "q1_ns", "q3_ns", "iqr_ns",
           "min_ns", "max_ns", "growth"]


def read(folder):
    """Return the environment and the rows by (experiment, size). Stop if data is missing."""
    raw, details = folder / "raw.csv", folder / "environment.json"
    try:
        environment = json.loads(details.read_text())
        runs = environment["runs"]
        with open(raw, newline="") as file:
            lines = list(csv.reader(file))
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit(f"{folder}: could not read the results. {type(error).__name__}: {error}")
    if type(runs) is not int:  # isinstance would also accept true
        sys.exit(f"{details}: runs must be a whole number, not {runs!r}")
    if not lines or lines[0] != COLUMNS:
        sys.exit(f"{raw}: expected the columns {', '.join(COLUMNS)}")

    conditions = {(experiment, size): [] for experiment, size, *_ in workloads.CONDITIONS}
    for number, line in enumerate(lines[1:], 2):
        try:
            # int alone would also accept a sign, spaces and underscores.
            if len(line) != len(COLUMNS) or not all(v.isascii() and v.isdigit() for v in line[1:]):
                raise ValueError
            row = dict(zip(COLUMNS, [line[0], *map(int, line[1:])]))
            if min(row[time] for _, time, _ in STAGES) == 0:
                raise ValueError
            conditions[row["experiment"], row["size"]].append(row)
        except (ValueError, KeyError):
            sys.exit(f"{raw}:{number}: not a valid measurement: {','.join(line)}")

    for experiment, size, front, execute in workloads.CONDITIONS:
        rows, name = conditions[experiment, size], f"{raw}: experiment {experiment}, size {size}"
        if len(rows) != runs or {row["run"] for row in rows} != set(range(1, len(rows) + 1)):
            sys.exit(f"{name}: expected runs 1 to {runs} exactly once, got {len(rows)} rows")
        counts = workloads.expected(experiment, size)
        wanted = dict(front_repeats=front, execute_repeats=execute, tokens=counts["tokens"],
                      ast_nodes=counts["nodes"], steps=counts["steps"],
                      source_bytes=len(workloads.program(experiment, size)))
        for row in rows:
            for column, value in wanted.items():
                if row[column] != value:
                    sys.exit(f"{name}: run {row['run']} has {column} {row[column]}, "
                             f"expected {value}")
    for run in range(1, runs + 1):
        order = sorted(r["position"] for rows in conditions.values() for r in rows
                       if r["run"] == run)
        if order != list(range(1, len(conditions) + 1)):
            sys.exit(f"{raw}: run {run} has positions {order}, expected 1 to {len(conditions)} "
                     "exactly once")
    if runs < MINIMUM_RUNS:
        sys.exit(f"{raw}: {runs} runs per condition are too few. Record at least {MINIMUM_RUNS}.")
    return environment, conditions


def times(rows, time, repeats):
    """Nanoseconds for one program in every run."""
    return [row[time] / row[repeats] for row in rows]


def summarize(conditions):
    """One row per condition and stage. Growth compares the median with the previous size."""
    summary, previous = [], {}
    for (experiment, size), rows in conditions.items():
        for stage, time, repeats in STAGES:
            values = times(rows, time, repeats)
            q1, median, q3 = statistics.quantiles(values, n=4, method="inclusive")
            before = previous.get((experiment, stage))
            previous[experiment, stage] = median
            summary.append(dict(zip(SUMMARY, [
                experiment, size, stage, len(values), median, q1, q3, q3 - q1,
                min(values), max(values), median / before if before else ""])))
    return summary


def notes(environment):
    """Deviations from the plan that a reader of the tables has to know."""
    if environment["runs"] != PLANNED_RUNS:
        yield f"The plan asks for {PLANNED_RUNS} runs, but this data has {environment['runs']}."
    if environment.get("modified_files") is not False:
        yield "The recorded commit does not fully describe the measured source code."
    missing = [key for key in SETUP
               if str(environment.get(key) or "unknown").strip() in ("", "unknown")]
    if missing:
        yield f"The environment does not record: {', '.join(missing)}."


def markdown(environment, conditions, summary):
    lines = ["# Results", "",
             "Calculated from `raw.csv` with `make results`. Do not edit this file by hand.", "",
             f"Times are for one program, over {environment['runs']} runs per condition. IQR is "
             "the interquartile range. Growth",
             "compares the median with the next smaller size, which is ten times smaller."]
    for note in notes(environment):
        lines += ["", f"**Note:** {note}"]
    for experiment, (title, label) in EXPERIMENTS.items():
        lines += ["", f"## Experiment {experiment}: {title}", "",
                  f"| {label} | Stage | Median (µs) | IQR (µs) | IQR / median | Growth |",
                  "| ---: | --- | ---: | ---: | ---: | ---: |"]
        for row in summary:
            if row["experiment"] == experiment:
                growth = f"{row['growth']:.2f}×" if row["growth"] else "–"
                lines.append(
                    f"| {row['size']:,} | {row['stage']} | {row['median_ns'] / 1000:,.3f} "
                    f"| {row['iqr_ns'] / 1000:,.3f} | {row['iqr_ns'] / row['median_ns']:.1%} "
                    f"| {growth} |")
        lines += ["", f"| {label} | Source bytes | Tokens | AST nodes | Steps |",
                  "| ---: | ---: | ---: | ---: | ---: |"]
        for (name, size), rows in conditions.items():
            if name == experiment:
                lines.append("| " + " | ".join(f"{value:,}" for value in [
                    size, *(rows[0][column] for column in
                            ("source_bytes", "tokens", "ast_nodes", "steps"))]) + " |")
    lines += ["", "## Environment", "", "| | |", "| --- | --- |"]
    lines += [f"| {key} | {value} |" for key, value in environment.items()]
    return "\n".join(lines) + "\n"


def load_pyplot():
    """Return pyplot, or stop if it is missing or too old. Call this before writing."""
    try:
        import matplotlib
        found = f"found {matplotlib.__version__}"
        if getattr(matplotlib, "__version_info__", (0,)) >= MATPLOTLIB:
            matplotlib.use("Agg")
            from matplotlib import pyplot
            return pyplot
    except ImportError as error:
        found = str(error)
    sys.exit(f"The charts need Matplotlib {'.'.join(map(str, MATPLOTLIB))} or newer ({found}). "
             "Run: python3 -m pip install --upgrade matplotlib\n"
             "Use --tables-only to write just the tables. Nothing was written.")


def charts(plt, folder, conditions, summary):
    plt.rcParams.update({
        "font.size": 9, "axes.titlesize": 10, "axes.titlelocation": "left",
        "axes.edgecolor": "#9c9c9c", "axes.spines.top": False, "axes.spines.right": False,
        "axes.grid": True, "axes.axisbelow": True, "grid.color": "#e6e6e6",
        "text.color": "#191919", "axes.labelcolor": "#666666",
        "xtick.color": "#666666", "ytick.color": "#666666", "legend.frameon": False})
    # Markers differ too, so the stages stay apart in a grayscale print. In experiment B
    # lexing and parsing nearly coincide. Parsing is drawn on top as a dashed line with
    # hollow markers, so the lexing line stays visible through it.
    styles = dict(zip([stage for stage, *_ in STAGES], [
        ("#257de0", "o", dict(markersize=6)),
        ("#f47230", "s", dict(markersize=10, linestyle="--", markerfacecolor="none",
                              markeredgewidth=1.5)),
        ("#00b894", "^", dict(markersize=8))]))

    for experiment, (title, label) in EXPERIMENTS.items():
        figure, axes = plt.subplots(figsize=(6.5, 3.8), layout="constrained")
        for stage, (color, marker, look) in styles.items():
            rows = [r for r in summary if (r["experiment"], r["stage"]) == (experiment, stage)]
            sizes, medians = [r["size"] for r in rows], [r["median_ns"] / 1000 for r in rows]
            axes.plot(sizes, medians, color=color, marker=marker, label=stage, linewidth=2,
                      **look)
        # On two logarithmic axes, linear growth is parallel to this line.
        start = 2 * max(r["median_ns"] / 1000 for r in summary
                        if (r["experiment"], r["size"]) == (experiment, sizes[0]))
        axes.plot(sizes, [start * size / sizes[0] for size in sizes], color="#9c9c9c",
                  linewidth=1, linestyle=":", label="Linear growth")
        axes.set(xscale="log", yscale="log", xlabel=label, ylabel="Time for one program (µs)",
                 title=f"Experiment {experiment}: {title}, median of {rows[0]['runs']} runs")
        axes.set_xticks(sizes, [f"{size:,}" for size in sizes])
        axes.yaxis.set_major_formatter(lambda value, _: f"{value:,g}")
        axes.minorticks_off()
        figure.legend(loc="outside lower center", ncols=4)
        figure.savefig(folder / f"experiment-{experiment.lower()}.png", dpi=200)
        plt.close(figure)

    # The spread is too small to see above, so show it relative to each median. The bar is
    # the IQR and every mark is one run.
    figure, both = plt.subplots(1, 2, figsize=(6.5, 3.8), sharey=True, layout="constrained")
    for axes, (experiment, (_, label)) in zip(both, EXPERIMENTS.items()):
        sizes = [size for name, size in conditions if name == experiment]
        for index, size in enumerate(sizes):
            for shift, (stage, time, repeats) in zip((-0.25, 0, 0.25), STAGES):
                values = times(conditions[experiment, size], time, repeats)
                q1, median, q3 = statistics.quantiles(values, n=4, method="inclusive")
                axes.bar(index + shift, 100 * (q3 - q1) / median, 0.2,
                         bottom=100 * (q1 / median - 1), color=styles[stage][0], alpha=0.25)
                axes.scatter([index + shift] * len(values),
                             [100 * (value / median - 1) for value in values],
                             color=styles[stage][0], marker=styles[stage][1], s=18, alpha=0.8,
                             linewidths=0, label=stage if axes is both[0] and not index else None)
        axes.axhline(0, color="#9c9c9c", linewidth=1)
        axes.set(xlabel=label, title=f"Experiment {experiment}: every run and IQR")
        axes.set_xticks(range(len(sizes)), [f"{size:,}" for size in sizes])
        axes.grid(axis="x", visible=False)
    both[0].set_ylabel("Difference from the median (%)")
    figure.legend(loc="outside lower center", ncols=3)
    figure.savefig(folder / "variation.png", dpi=200)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", type=Path, help="folder with raw.csv and environment.json")
    parser.add_argument("--tables-only", action="store_true", help="skip the charts")
    args = parser.parse_args()
    folder = args.folder
    # An input that links to an output would lose its data, just like the reverse.
    workloads.refuse_links(folder / name for name in INPUTS + OUTPUTS)
    environment, conditions = read(folder)
    plt = None if args.tables_only else load_pyplot()

    summary = summarize(conditions)
    with open(folder / "summary.csv", "w", newline="") as file:
        writer = csv.DictWriter(file, SUMMARY, lineterminator="\n")
        writer.writeheader()
        writer.writerows(summary)
    (folder / "summary.md").write_text(markdown(environment, conditions, summary),
                                       encoding="utf-8")
    if plt:
        charts(plt, folder, conditions, summary)
    for note in notes(environment):
        print(f"Note: {note}")
    print(f"Summary of {environment['runs']} runs per condition in {folder}")


if __name__ == "__main__":
    main()
