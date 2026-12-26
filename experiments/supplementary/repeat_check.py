"""Time two programs of experiment A with 1 and 10 repetitions each.

This supplementary check is not part of the final data. See README.md in this folder.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
from pathlib import Path
import platform
import random
import statistics
import sys

EXPERIMENTS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(EXPERIMENTS))
from run import COLUMNS, SEED, git_state, measure, output, processor

CONDITIONS = [(1000, 1), (1000, 10), (10000, 1), (10000, 10)]  # assignments, repetitions
RUNS = 15
# The unit of each stage is the work that grows with the source.
STAGES = [("Lexing per token", "lex_ns", "front_repeats", "tokens"),
          ("Parsing per node", "parse_ns", "front_repeats", "ast_nodes"),
          ("Execution per step", "execute_ns", "execute_repeats", "steps")]


def record(folder):
    """Write raw.csv and environment.json to a new folder."""
    try:
        folder.mkdir(parents=True)
    except FileExistsError:
        sys.exit(f"{folder} already exists. Choose a new folder. Nothing was measured.")
    info = dict(line.split("=", 1) for line in output("build/bench", "--info").splitlines())
    environment = dict(
        started_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"), **git_state(),
        processor=processor(), system=f"{platform.system()} {platform.release()}",
        machine=platform.machine(), python=platform.python_version(), **info,
        runs=RUNS, order_seed=SEED)
    rng = random.Random(SEED)
    with open(folder / "raw.csv", "w", newline="") as file:
        writer = csv.DictWriter(file, COLUMNS, lineterminator="\n")
        writer.writeheader()
        for run in range(1, RUNS + 1):
            for position, (size, repeats) in enumerate(rng.sample(CONDITIONS, 4), 1):
                program = EXPERIMENTS / f"results/programs/A-{size}.ml"
                writer.writerow(dict(experiment="A", size=size, run=run, position=position,
                                     **measure("A", size, repeats, repeats, program)))
    (folder / "environment.json").write_text(json.dumps(environment, indent=2) + "\n")


def summarize(folder):
    """Print the median and IQR of time / repetitions / units in nanoseconds."""
    with open(folder / "raw.csv", newline="") as file:
        rows = list(csv.DictReader(file))
    print("| Assignments | Repetitions | " + " | ".join(name for name, *_ in STAGES) + " |")
    print("| ---: " * (2 + len(STAGES)) + "|")
    for size, repeats in CONDITIONS:
        cells = []
        for _, time, count, unit in STAGES:
            values = [int(r[time]) / int(r[count]) / int(r[unit]) for r in rows
                      if (int(r["size"]), int(r["front_repeats"])) == (size, repeats)]
            q1, median, q3 = statistics.quantiles(values, n=4, method="inclusive")
            cells.append(f"{median:.1f} ns (IQR {q3 - q1:.1f})")
        print(f"| {size:,} | {repeats} | {' | '.join(cells)} |")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("action", choices=["record", "summarize"])
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    record(args.folder) if args.action == "record" else summarize(args.folder)
