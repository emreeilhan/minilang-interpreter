"""Check the benchmark's argument handling and the protection of existing results."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

results = []


def check(key, purpose, command, code, err, unchanged=None, out=""):
    """err must appear in stderr and out in stdout. Without out, stdout must be empty.
    unchanged is a file that must keep its content."""
    before = unchanged.read_bytes() if unchanged else None
    proc = subprocess.run(command, capture_output=True, text=True, timeout=60)
    passed = proc.returncode == code and err in proc.stderr
    passed = passed and (out in proc.stdout if out else not proc.stdout)
    passed = passed and (not unchanged or unchanged.read_bytes() == before)
    status = "PASS" if passed else "FAIL"
    expected = dict(exit=code, stdout_contains=out, stderr_contains=err)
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

# The guard must still let a trial replace an earlier trial.
trial = Path("build/experiments-guard-trial")
shutil.rmtree(trial, ignore_errors=True)
trial.mkdir()
(trial / "raw.csv").write_text("old\n")
check("BEN-016", "A trial under build/ can be replaced",
      [*runner, str(trial), "--overwrite"], 0, "", out="This is a trial.")
if (trial / "raw.csv").read_text() == "old\n":
    sys.exit("The trial was not replaced.")

# No path may lead the runner to files elsewhere, with or without --overwrite.
with tempfile.TemporaryDirectory(prefix="guard-", dir="experiments") as outside:
    outside = Path(outside).resolve()
    for name in ("raw.csv", "environment.json", "programs/A-100.ml"):
        shutil.copy(folder / name, outside)
    raw, source = outside / "raw.csv", outside / "A-100.ml"
    source.write_text("keep\n")
    links = Path("build/experiments-links")
    shutil.rmtree(links, ignore_errors=True)
    links.mkdir()
    (links / "folder").symlink_to(outside, target_is_directory=True)
    for name in ("result/raw.csv", "first/programs/A-100.ml", "last/programs/B-100000.ml"):
        (links / name).parent.mkdir(parents=True)
        (links / name).symlink_to(raw)
    (links / "programs").mkdir()
    (links / "programs/programs").symlink_to(outside, target_is_directory=True)
    (links / "hard/programs").mkdir(parents=True)
    os.link(raw, links / "hard/programs/A-100.ml")
    outer, linked = "--overwrite is only allowed under", "is a link"
    for number, purpose, out, options, err, unchanged in [
        (12, "--overwrite outside build/", outside, ["--overwrite"], outer, raw),
        (13, "--overwrite where .. leaves build/", f"build/../experiments/{outside.name}",
         ["--overwrite"], outer, raw),
        (14, "--overwrite through a linked folder", links / "folder", ["--overwrite"], outer, raw),
        (15, "--overwrite through a linked result file", links / "result", ["--overwrite"],
         linked, raw),
        (17, "A linked program file", links / "first", [], linked, raw),
        (18, "A link in place of the last program file", links / "last", [], linked, raw),
        (19, "A linked programs folder", links / "programs", [], linked, source),
        (20, "A hard link in place of a program file", links / "hard", [], linked, raw),
    ]:
        check(f"BEN-{number:03}", f"{purpose} is refused", [*runner, str(out), *options], 1,
              err, unchanged)
    check("BEN-021", "workloads.py refuses a linked program file on its own",
          [sys.executable, "-B", "experiments/workloads.py", str(links / "first/programs")], 1,
          linked, raw)
    if (outside / "programs").exists() or (links / "last/programs/A-100.ml").exists():
        sys.exit("The runner must refuse before it writes anything.")

report = Path("build/benchmark-results.json")
failed = sum(r["status"] == "FAIL" for r in results)
report.write_text(json.dumps(dict(total=len(results), failed=failed, passed=len(results) - failed,
                                  cases=results), indent=2) + "\n")
print(f"{len(results) - failed}/{len(results)} passed. Report: {report}")
sys.exit(int(bool(failed)))
