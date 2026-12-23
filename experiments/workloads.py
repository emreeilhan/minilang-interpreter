"""Generate the MiniLang programs for both experiments.

Run this file to write them to a folder: python3 experiments/workloads.py FOLDER
"""
from pathlib import Path
import sys

# (experiment, size, scans and parses per measurement, executions per measurement).
# In A the repetitions shrink as the source grows, so each measurement covers 10,000
# assignments. In B the source hardly changes, so scanning and parsing repeat equally
# often, while each measurement executes 100,000 iterations.
CONDITIONS = [
    ("A", 100, 100, 100), ("A", 1000, 10, 10), ("A", 10000, 1, 1),
    ("B", 1000, 1000, 100), ("B", 10000, 1000, 10), ("B", 100000, 1000, 1),
]


def assignments(count):
    """Experiment A: the source grows, one statement per line."""
    return "let x = 0;\n" + "x = x + 1;\n" * count + "print(x);\n"


def loop(iterations):
    """Experiment B: only the number in the condition changes."""
    return f"""let i = 0;
let total = 0;

while (i < {iterations}) {{
    total = total + i;
    i = i + 1;
}}

print(total);
"""


def program(experiment, size):
    return assignments(size) if experiment == "A" else loop(size)


def expected(experiment, size):
    """Exact output, tokens, AST nodes and execution steps, derived by hand."""
    if experiment == "A":
        return dict(output=str(size), tokens=6 * size + 11, nodes=4 * size + 5, steps=size + 2)
    # Per iteration one condition and two assignments, plus the final condition.
    return dict(output=str(size * (size - 1) // 2), tokens=36, nodes=20, steps=3 * size + 5)


def write(folder):
    """Write every program and return its path by (experiment, size)."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    paths = {}
    for experiment, size, *_ in CONDITIONS:
        paths[experiment, size] = path = folder / f"{experiment}-{size}.ml"
        path.write_text(program(experiment, size))
    return paths


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for path in write(sys.argv[1]).values():
        print(path)
