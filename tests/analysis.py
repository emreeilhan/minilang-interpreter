"""Check the statistics, tables and input checks of experiments/analyze.py."""
import csv
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, "experiments")
from analyze import MATPLOTLIB, OUTPUTS
from run import COLUMNS
import workloads

folder = Path("build/analysis")
results = []


def data(runs=10):
    """Known times. Runs take 1, 2, ... units and run 10 is an outlier of 1,000 units.

    One unit is the size for lexing, twice the size for parsing and a constant 300 ns for
    execution. That makes median, quartiles and growth easy to calculate by hand.
    """
    rows = []
    for run in range(1, runs + 1):
        factor = 1000 if run == 10 else run
        for position, (experiment, size, front, execute) in enumerate(workloads.CONDITIONS, 1):
            counts = workloads.expected(experiment, size)
            rows.append(dict(zip(COLUMNS, [
                experiment, size, run, position, front, execute, factor * size * front,
                factor * 2 * size * front, factor * 300 * execute, counts["tokens"],
                counts["nodes"], counts["steps"], len(workloads.program(experiment, size))])))
    return rows


def write(rows, environment):
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    with open(folder / "raw.csv", "w", newline="") as file:
        writer = csv.DictWriter(file, COLUMNS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    (folder / "environment.json").write_text(json.dumps(environment))


def analyze(*options, modules=None):
    """Run the script. modules is a folder with packages that hide the installed ones."""
    command = [sys.executable, "-B", "experiments/analyze.py", str(folder), *options]
    env = dict(os.environ, PYTHONPATH=str(modules)) if modules else None
    return subprocess.run(command, capture_output=True, text=True, timeout=60, env=env)


def files():
    return {path.name: path.read_bytes() for path in folder.iterdir()}


def record(key, purpose, expected, actual, status=None):
    status = status or ("PASS" if actual == expected else "FAIL")
    results.append(dict(id=key, purpose=purpose, expected=expected, actual=actual, status=status))
    print(f"[{status}] {key}  {purpose}")
    if status == "FAIL":
        print("Expected", expected, "Got", actual)


def refused(key, purpose, message, options=("--tables-only",), modules=None):
    """The analysis must stop with this message and leave every file as it was."""
    old = files()
    proc = analyze(*options, modules=modules)
    actual = dict(exit=proc.returncode, message=message in proc.stderr, unchanged=files() == old)
    record(key, purpose, dict(exit=1, message=True, unchanged=True), actual)
    if results[-1]["status"] == "FAIL":
        print(proc.stderr)


clean = dict(runs=10, modified_files=False, commit="abc", processor="CPU", system="OS",
             machine="x", compiler="test", flags="-O2")
write(data(), clean)
before = files()
proc = analyze("--tables-only")
if proc.returncode:
    sys.exit(f"The analysis failed on valid data:\n{proc.stderr}")
with open(folder / "summary.csv", newline="") as file:
    summary = {(r["experiment"], int(r["size"]), r["stage"]): r for r in csv.DictReader(file)}


def statistic(row, *names):
    return [float(summary[row][name]) for name in names]


# The times are 1 to 9 and 1,000 units. The quartiles lie at positions 2.25 and 6.75
# when counting from zero, so they are 3.25 and 7.75 units. The median is 5.5.
record("ANA-001", "Median, quartiles and IQR for one program", [550, 325, 775, 450],
       statistic(("A", 100, "Lexing"), "median_ns", "q1_ns", "q3_ns", "iqr_ns"))
record("ANA-002", "Parsing uses its own times", [1100, 900],
       statistic(("A", 100, "Parsing"), "median_ns", "iqr_ns"))
record("ANA-003", "Execution uses its own repetitions", [1650, 1350],
       statistic(("B", 1000, "Execution"), "median_ns", "iqr_ns"))
record("ANA-004", "A slow run stays in the data", [10, 100000],
       statistic(("A", 100, "Lexing"), "runs", "max_ns"))
record("ANA-005", "Growth compares with the previous size", ["", 10.0, 1.0],
       [summary["B", 1000, "Lexing"]["growth"], *statistic(("B", 100000, "Lexing"), "growth"),
        *statistic(("A", 10000, "Execution"), "growth")])
text = (folder / "summary.md").read_text(encoding="utf-8")
record("ANA-006", "Tables show the same values", [True, True, True, False], [
    line in text for line in ("| 1,000 | Lexing | 5.500 | 4.500 | 81.8% | 10.00× |",
                              "| 10,000 | 110,021 | 60,011 | 40,005 | 10,002 |",
                              "| compiler | test |", "**Note:**")])
first = files()
proc = analyze("--tables-only")
second = files()
record("ANA-007", "A second analysis succeeds, gives the same tables and keeps both inputs",
       dict(exit=0, same_files=True, same_inputs=True),
       dict(exit=proc.returncode, same_files=second == first,
            same_inputs={name: second[name] for name in before} == before))

write(data(6), dict(clean, runs=6, modified_files=True))
proc = analyze("--tables-only")
text = (folder / "summary.md").read_text(encoding="utf-8")
record("ANA-008", "Deviations from the plan are reported", [0, 2, 2],
       [proc.returncode, proc.stdout.count("Note:"), text.count("**Note:**")])

write(data(4), dict(clean, runs=4))
refused("ANA-009", "Fewer than five runs", "4 runs per condition are too few")
write(data()[:-1], clean)
refused("ANA-010", "A missing measurement", "size 100000: expected runs 1 to 10 exactly once")
rows = data()
rows[6]["run"] = 1
write(rows, clean)
refused("ANA-011", "The same run twice", "size 100: expected runs 1 to 10 exactly once")
for number, purpose, column, value, message in [
    (12, "A count that does not match the program", "steps", 1, "has steps 1, expected 102"),
    (13, "Repeats that do not match the plan", "front_repeats", 7, "expected 100"),
    (14, "A time of zero", "lex_ns", 0, "raw.csv:2: not a valid measurement"),
    (15, "Text instead of a number", "parse_ns", "fast", "raw.csv:2: not a valid measurement"),
    (16, "An unknown size", "size", 500, "raw.csv:2: not a valid measurement"),
    (22, "A negative source size", "source_bytes", -1, "raw.csv:2: not a valid measurement"),
    (23, "A wrong source size", "source_bytes", 1, "has source_bytes 1, expected 1121"),
    (24, "Position zero", "position", 0, "run 1 has positions [0, 2, 3, 4, 5, 6]"),
    (25, "The same position twice", "position", 2, "run 1 has positions [2, 2, 3, 4, 5, 6]"),
    (26, "A number with an underscore", "lex_ns", "1_000", "raw.csv:2: not a valid measurement"),
]:
    rows = data()
    rows[0][column] = value
    write(rows, clean)
    refused(f"ANA-{number:03}", purpose, message)
for number, runs in [(27, 10.9), (28, "10"), (29, True)]:
    write(data(), dict(clean, runs=runs))
    refused(f"ANA-{number:03}", f"A run count of {runs!r}", "runs must be a whole number")
write(data(), clean)
raw = folder / "raw.csv"
raw.write_text(raw.read_text().replace("lex_ns", "lex_ms", 1))
refused("ANA-017", "Unexpected columns", "expected the columns")
write(data(), clean)
(folder / "environment.json").unlink()
refused("ANA-018", "Missing environment", "could not read the results")
write(data(), clean)
(folder / "summary.csv").symlink_to("raw.csv")
refused("ANA-019", "A table that links to the raw data", "is a link")
record("ANA-020", "The linked raw data is unchanged", True, raw.read_bytes() == before["raw.csv"])
for number, source, table in [(30, "raw.csv", "summary.csv"),
                              (31, "environment.json", "summary.md")]:
    write(data(), clean)
    (folder / source).rename(folder / table)
    (folder / source).symlink_to(table)
    refused(f"ANA-{number:03}", f"{source} links to {table}", f"{source} is a link")

write(data(), dict(clean, processor="unknown", system=" ", flags=None))
proc = analyze("--tables-only")
note = "The environment does not record: processor, system, flags."
record("ANA-032", "Missing computer and compiler details are reported", [0, True, True],
       [proc.returncode, note in proc.stdout,
        note in (folder / "summary.md").read_text(encoding="utf-8")])

# Small stand-ins for Matplotlib test the version check on every computer.
old, absent = Path("build/matplotlib-old"), Path("build/matplotlib-absent")
for modules, code in [(old, '__version__ = "3.6.3"\n__version_info__ = (3, 6, 3)\n'),
                      (absent, 'raise ImportError("not installed")\n')]:
    (modules / "matplotlib").mkdir(parents=True, exist_ok=True)
    (modules / "matplotlib/__init__.py").write_text(code)
write(data(), clean)
refused("ANA-033", "Matplotlib 3.6.3 stops before writing", "3.7 or newer (found 3.6.3)",
        options=(), modules=old)
refused("ANA-034", "Missing Matplotlib stops before writing", "3.7 or newer (not installed)",
        options=(), modules=absent)
proc = analyze("--tables-only", modules=old)
record("ANA-035", "--tables-only does not need Matplotlib",
       [0, ["environment.json", "raw.csv", "summary.csv", "summary.md"]],
       [proc.returncode, sorted(files())])

# Only the charts need a package, so the other cases also run without it.
try:
    import matplotlib
    usable = getattr(matplotlib, "__version_info__", (0,)) >= MATPLOTLIB
except ImportError:
    usable = False
if usable:
    write(data(), clean)
    proc = analyze()
    written = files()
    record("ANA-021", "All three charts are written", [0, True, True, True],
           [proc.returncode] + [written.get(name, b"").startswith(b"\x89PNG\r\n\x1a\n")
                                for name in OUTPUTS if name.endswith(".png")])
    if proc.returncode:
        print(proc.stderr)
else:
    record("ANA-021", "All three charts are written", "Matplotlib 3.7",
           "not installed or too old", "SKIP")

report = Path("build/analysis-results.json")
failed, skipped = (sum(r["status"] == s for r in results) for s in ("FAIL", "SKIP"))
passed = len(results) - failed - skipped
report.write_text(json.dumps(dict(total=len(results), failed=failed, skipped=skipped,
                                  passed=passed, cases=results), indent=2) + "\n")
print(f"{passed}/{len(results)} passed, {skipped} skipped. Report: {report}")
sys.exit(int(bool(failed)))
