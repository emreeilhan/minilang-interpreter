"""Check the statistics, tables and input checks of experiments/analyze.py."""
import csv
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, "experiments")
from run import COLUMNS
import workloads

folder = Path("build/analysis")
TABLES, CHARTS = ["summary.csv", "summary.md"], ["experiment-a.png", "experiment-b.png",
                                                  "variation.png"]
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


def analyze(*options):
    command = [sys.executable, "-B", "experiments/analyze.py", str(folder), *options]
    return subprocess.run(command, capture_output=True, text=True, timeout=60)


def record(key, purpose, expected, actual, status=None):
    status = status or ("PASS" if actual == expected else "FAIL")
    results.append(dict(id=key, purpose=purpose, expected=expected, actual=actual, status=status))
    print(f"[{status}] {key}  {purpose}")
    if status == "FAIL":
        print("Expected", expected, "Got", actual)


def refused(key, purpose, message):
    """The analysis must stop with this message and write nothing."""
    proc = analyze("--tables-only")
    written = [name for name in TABLES + CHARTS
               if (folder / name).exists() and not (folder / name).is_symlink()]
    actual = dict(exit=proc.returncode, message=message in proc.stderr, written=written)
    record(key, purpose, dict(exit=1, message=True, written=[]), actual)
    if results[-1]["status"] == "FAIL":
        print(proc.stderr)


clean = dict(runs=10, modified_files=False, compiler="test")
write(data(), clean)
before = (folder / "raw.csv").read_bytes()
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
analyze("--tables-only")
record("ANA-007", "A second analysis gives the same tables and keeps the raw data", [True, True],
       [(folder / "summary.md").read_text(encoding="utf-8") == text,
        (folder / "raw.csv").read_bytes() == before])

write(data(6), dict(runs=6, modified_files=True))
proc = analyze("--tables-only")
text = (folder / "summary.md").read_text(encoding="utf-8")
record("ANA-008", "Deviations from the plan are reported", [0, 2, 2],
       [proc.returncode, proc.stdout.count("Note:"), text.count("**Note:**")])

write(data(4), dict(runs=4))
refused("ANA-009", "Fewer than five runs", "4 runs per condition are too few")
write(data()[:-1], clean)
refused("ANA-010", "A missing measurement", "size 100000: expected runs 1 to 10 exactly once")
rows = data()
rows[6]["run"] = 1
write(rows, clean)
refused("ANA-011", "The same run twice", "size 100: expected runs 1 to 10 exactly once")
for number, purpose, column, value, message in [
    (12, "A count that does not match the program", "steps", 1, "unexpected repeats or counts"),
    (13, "Repeats that do not match the plan", "front_repeats", 7, "unexpected repeats or counts"),
    (14, "A time of zero", "lex_ns", 0, "raw.csv:2: not a valid measurement"),
    (15, "Text instead of a number", "parse_ns", "fast", "raw.csv:2: not a valid measurement"),
    (16, "An unknown size", "size", 500, "raw.csv:2: not a valid measurement"),
]:
    rows = data()
    rows[0][column] = value
    write(rows, clean)
    refused(f"ANA-{number:03}", purpose, message)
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
record("ANA-020", "The linked raw data is unchanged", True, raw.read_bytes() == before)

# Only the charts need a package, so the other cases also run without it.
if importlib.util.find_spec("matplotlib"):
    write(data(), clean)
    proc = analyze()
    signature = b"\x89PNG\r\n\x1a\n"
    record("ANA-021", "All three charts are written", [0, True, True, True],
           [proc.returncode] + [(folder / name).exists() and
                                (folder / name).read_bytes().startswith(signature)
                                for name in CHARTS])
    if proc.returncode:
        print(proc.stderr)
else:
    record("ANA-021", "All three charts are written", "Matplotlib", "not installed", "SKIP")

report = Path("build/analysis-results.json")
failed, skipped = (sum(r["status"] == s for r in results) for s in ("FAIL", "SKIP"))
passed = len(results) - failed - skipped
report.write_text(json.dumps(dict(total=len(results), failed=failed, skipped=skipped,
                                  passed=passed, cases=results), indent=2) + "\n")
print(f"{passed}/{len(results)} passed, {skipped} skipped. Report: {report}")
sys.exit(int(bool(failed)))
