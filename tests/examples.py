"""Run every program in examples/ and compare it with its expected output files."""
import json
from pathlib import Path
import subprocess
import sys

# Each name has a .ml program and a .out file with the exact stdout. Programs that
# must fail also have an .err file with the exact stderr. The file error uses a
# path that does not exist on purpose.
CASES = [
    ("EXA-001", "arithmetic", "Precedence, parentheses and unary operators", []),
    ("EXA-002", "grades", "Comparisons and nested conditionals", []),
    ("EXA-003", "factorial", "Variables, multiplication and a while loop", []),
    ("EXA-004", "fibonacci", "Repeated assignment and loop execution", []),
    ("EXA-005", "average", "Accumulation and division", []),
    ("EXA-006", "pattern", "Nested loops and output", []),
    ("EXA-007", "scope", "Shadowing, outer assignment and local variables", []),
    ("EXA-008", "short_circuit", "Logical operators avoid an invalid calculation", []),
    ("EXA-009", "errors/no_such_file", "File error", []),
    ("EXA-010", "errors/lexical", "Lexical error prevents all output", []),
    ("EXA-011", "errors/syntax", "Syntax error after an early print prevents all output", []),
    ("EXA-012", "errors/runtime", "Runtime error keeps earlier output", []),
    ("EXA-013", "errors/resource_limit", "Step limit stops an infinite loop", ["--max-steps", "1000"]),
]
folder = Path("examples")
TIMEOUT = 10  # seconds, far above the normal run time even with sanitizers


def read(path):
    return path.read_text() if path.exists() else ""


def run(command):
    try:
        proc = subprocess.run(command, capture_output=True, text=True, timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        return dict(exit=None, stdout="", stderr=f"stopped after {TIMEOUT} seconds")
    return dict(exit=proc.returncode, stdout=proc.stdout, stderr=proc.stderr)


results = []
for key, name, purpose, options in CASES:
    base = folder / name
    source, err = base.with_suffix(".ml"), read(base.with_suffix(".err"))
    expected = dict(exit=1 if err else 0, stdout=base.with_suffix(".out").read_text(), stderr=err)
    command = ["./minilang", *options, source.as_posix()]
    actual = run(command)
    status = "PASS" if actual == expected else "FAIL"
    results.append(dict(id=key, purpose=purpose, command=command, input=read(source),
                        expected=expected, actual=actual, status=status))
    print(f"[{status}] {key}  {purpose}")
    if status == "FAIL":
        print("Expected", expected, "Got", actual)

# A program without a case would never be checked, so it fails the whole run.
listed = {folder / (name + ".ml") for _, name, _, _ in CASES}
unlisted = sorted(path.as_posix() for path in set(folder.rglob("*.ml")) - listed)
if unlisted:
    print("[FAIL] Programs without a test case:", *unlisted)

report = Path("build/examples-results.json")
report.parent.mkdir(exist_ok=True)
failed = sum(r["status"] == "FAIL" for r in results)
report.write_text(json.dumps(dict(status="FAIL" if failed or unlisted else "PASS",
                                  total=len(results), failed=failed, passed=len(results) - failed,
                                  programs_without_case=unlisted, cases=results), indent=2) + "\n")
print(f"{len(results) - failed}/{len(results)} passed. Report: {report}")
sys.exit(int(bool(failed or unlisted)))
