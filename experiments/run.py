"""Collect raw timings for both experiments. Use `make bench` to build and run it."""
import argparse
import csv
from datetime import datetime, timezone
import json
from pathlib import Path
import platform
import random
import subprocess
import sys

import workloads

SEED = 3005
COLUMNS = ["experiment", "size", "run", "position", "front_repeats",
           "execute_repeats", "lex_ns", "parse_ns", "execute_ns", "tokens", "ast_nodes",
           "steps", "source_bytes"]


def output(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout.strip()


def processor():
    try:
        if platform.system() == "Darwin":
            return output("sysctl", "-n", "machdep.cpu.brand_string")
        for line in Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("model name"):
                return line.split(":", 1)[1].strip()
    except (OSError, subprocess.CalledProcessError):
        pass
    return platform.processor() or "unknown"


def git_state():
    try:
        return dict(commit=output("git", "rev-parse", "HEAD"),
                    modified_files=bool(output("git", "status", "--porcelain")))
    except (OSError, subprocess.CalledProcessError):
        return dict(commit="unknown", modified_files=None)


def verify(paths):
    """Run each program once through the CLI, so no timing covers a wrong result."""
    for (experiment, size), path in paths.items():
        wanted = workloads.expected(experiment, size)["output"]
        got = output("./minilang", str(path))
        if got != wanted:
            sys.exit(f"{path}: expected output {wanted}, got {got}")


def measure(experiment, size, front, execute, path):
    line = output("build/bench", str(path), str(front), str(execute))
    row = [int(v) for v in line.split(",")]
    values = dict(zip(COLUMNS[4:], row))
    wanted = workloads.expected(experiment, size)
    if [values["tokens"], values["ast_nodes"], values["steps"]] != \
            [wanted["tokens"], wanted["nodes"], wanted["steps"]]:
        sys.exit(f"{path}: expected {wanted}, got {values}")
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=int, default=10, help="measurements per condition")
    parser.add_argument("--out", type=Path, default=Path("build/experiments"))
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("--runs must be at least 1")

    # Read the state first, because writing results can modify tracked files.
    info = dict(line.split("=", 1) for line in output("build/bench", "--info").splitlines())
    environment = dict(
        started_utc=datetime.now(timezone.utc).isoformat(timespec="seconds"), **git_state(),
        processor=processor(), system=f"{platform.system()} {platform.release()}",
        machine=platform.machine(), python=platform.python_version(), **info,
        runs=args.runs, order_seed=SEED)
    paths = workloads.write(args.out / "programs")
    verify(paths)

    # Each round visits every condition once in a new order, so slow drift of the
    # machine does not favor one size. Each measurement is a separate process.
    rng = random.Random(SEED)
    rows = []
    for run in range(1, args.runs + 1):
        order = rng.sample(workloads.CONDITIONS, len(workloads.CONDITIONS))
        for position, (experiment, size, *repeats) in enumerate(order, 1):
            values = measure(experiment, size, *repeats, paths[experiment, size])
            rows.append(dict(experiment=experiment, size=size, run=run, position=position, **values))

    with open(args.out / "raw.csv", "w", newline="") as file:
        writer = csv.DictWriter(file, COLUMNS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    (args.out / "environment.json").write_text(json.dumps(environment, indent=2) + "\n")
    print(f"{len(rows)} measurements in {args.out / 'raw.csv'}")
    if args.runs < 5:
        print("This is a trial. The assignment requires at least five runs per condition.")


if __name__ == "__main__":
    main()
