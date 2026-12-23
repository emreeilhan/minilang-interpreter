"""Check the benchmark's argument handling and the protection of existing results."""
import json
from pathlib import Path
import shutil
import subprocess
import sys

results = []


def check(key, purpose, command, code, err, unchanged=None):
    """err must appear in stderr. unchanged is a file that must keep its content."""
    before = unchanged.read_bytes() if unchanged else None
    proc = subprocess.run(command, capture_output=True, text=True, timeout=60)
    passed = proc.returncode == code and err in proc.stderr and not proc.stdout
    passed = passed and (not unchanged or unchanged.read_bytes() == before)
    status = "PASS" if passed else "FAIL"
    expected = dict(exit=code, stdout="", stderr_contains=err)
    actual = dict(exit=proc.returncode, stdout=proc.stdout, stderr=proc.stderr)
    results.append(dict(id=key, purpose=purpose, command=command, expected=expected,
                        actual=actual, status=status))
    print(f"[{status}] {key}  {purpose}")
    if status == "FAIL":
        print("Expected", expected, "Got", actual)


# The round that `make test` has just measured provides a program and real results.
folder = Path("build/experiments-check")
source = str(folder / "programs/A-100.ml")
message = "must be whole numbers from 1 to 1000000."
for number, (purpose, front, execute) in enumerate([
    ("Negative repetitions", "-5", "1"), ("Negative executions", "1", "-1"),
    ("Zero repetitions", "0", "1"), ("Suffix after the number", "10k", "1"),
    ("Empty argument", "", "1"), ("Above the documented maximum", "1000001", "1"),
    ("Overflow", "1", "9" * 30),
], 1):
    check(f"BEN-{number:03}", purpose, ["build/bench", source, front, execute], 2, message)
check("BEN-008", "Missing arguments", ["build/bench", source], 2, "Usage: bench")
check("BEN-009", "Missing source file", ["build/bench", "build/no-such-file.ml", "1", "1"], 1,
      "could not open file")

# Work on copies, because a broken guard would replace the originals.
runner = [sys.executable, "-B", "experiments/run.py", "--runs", "1", "--out"]
for number, name in enumerate(["raw.csv", "environment.json"], 10):
    guarded = Path(f"build/experiments-guard-{number}")
    shutil.rmtree(guarded, ignore_errors=True)
    guarded.mkdir()
    shutil.copy(folder / name, guarded)
    check(f"BEN-{number:03}", f"Existing {name} is never replaced", [*runner, str(guarded)], 1,
          "already exist", guarded / name)
    if (guarded / "programs").exists():
        sys.exit("The runner must refuse before it writes anything.")

report = Path("build/benchmark-results.json")
failed = sum(r["status"] == "FAIL" for r in results)
report.write_text(json.dumps(dict(total=len(results), failed=failed, passed=len(results) - failed,
                                  cases=results), indent=2) + "\n")
print(f"{len(results) - failed}/{len(results)} passed. Report: {report}")
sys.exit(int(bool(failed)))
