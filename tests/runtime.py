"""Run runtime cases on prefix-notation trees and check the command line."""
import json
import os
from pathlib import Path
import select
import subprocess
import sys

folder = Path("build/cases")
folder.mkdir(parents=True, exist_ok=True)
results = []


def check(key, purpose, command, source, code, out, err=""):
    """err is the exact stderr text. A trailing ... accepts any remainder."""
    proc = subprocess.run(command, capture_output=True, text=True)
    err_ok = proc.stderr.startswith(err[:-3]) if err.endswith("...") else proc.stderr == err
    passed = (proc.returncode, proc.stdout) == (code, out) and err_ok
    record(key, purpose, command, source, dict(exit=code, stdout=out, stderr=err), proc, passed)


def record(key, purpose, command, source, expected, proc, passed):
    actual = dict(exit=proc.returncode, stdout=proc.stdout, stderr=proc.stderr)
    status = "PASS" if passed else "FAIL"
    results.append(dict(id=key, purpose=purpose, command=command, input=source,
                        expected=expected, actual=actual, status=status))
    print(f"[{status}] {key}  {purpose}")
    if not passed:
        print("Expected", expected, "Got", actual)


def tree(key, purpose, source, out="", error=None, steps=100000, mode="run"):
    """error is (line, column, text). The exit code is 1 when it is given."""
    path = folder / (key + ".tree")
    path.write_text(source)
    err = f"{path}:{error[0]}:{error[1]}: {error[2]}\n..." if error else ""
    check(key, purpose, ["build/test_runtime", mode, str(steps), str(path)],
          source, int(bool(error)), out, err)


# Expressions and number output
tree("RUN-001", "Nested arithmetic", "(print (+ 2 (* 3 4)) (* (+ 2 3) 4))", "14 20\n")
tree("RUN-002", "Left operand is the first operand", "(print (- (- 20 5) 3) (/ (/ 24 4) 2))", "12 3\n")
tree("RUN-003", "Decimal arithmetic", "(print (/ 7 2) (* 0.5 0.5) (+ 0.1 0.2))", "3.5 0.25 0.3\n")
tree("RUN-004", "Unary operators", "(print (- 5) (+ 5) (! 0) (! 7) (- (- 2)))", "-5 5 1 0 2\n")
tree("RUN-005", "Comparisons return 0 or 1",
     "(print (< 1 2) (<= 2 2) (> 1 2) (>= 1 2) (== 1 1) (!= 1 1))", "1 1 0 0 1 0\n")
tree("RUN-006", "Whole numbers, large values and negative zero",
     "(print 100 1000000 2432902008176640000 (- 0) (/ 1 3) (/ 1 1000000000))",
     "100 1000000 2432902008176640000 0 0.333333333333333 1e-09\n")
tree("RUN-007", "Logical operators normalize to 0 or 1",
     "(print (&& 5 7) (&& 5 0) (|| 0 9) (|| 0 0))", "1 0 1 0\n")
tree("RUN-008", "&& skips its right operand", "(print (&& 0 (/ 1 0)) (&& 0 missing))", "0 0\n")
tree("RUN-009", "|| skips its right operand", "(print (|| 1 (/ 1 0)) (|| 2 missing))", "1 1\n")
tree("RUN-010", "Strings, spacing and escapes",
     r'(print "Total:" 25 "a\tb\n\"\\") (print "")', 'Total: 25 a\tb\n"\\\n\n')

# Statements and scopes
tree("RUN-011", "True and false branches",
     '(if 1 {(print "yes")} {(print "no")}) (if 0 {(print "yes")} {(print "no")}) (if 0 {(print "x")})',
     "yes\nno\n")
tree("RUN-012", "Any nonzero condition is true", '(if (- 0.5) {(print "true")})', "true\n")
tree("RUN-013", "Zero iterations", '(while 0 {(print "never")}) (print "done")', "done\n")
tree("RUN-014", "Factorial loop",
     "(let n 5) (let r 1) (while (> n 1) {(= r (* r n)) (= n (- n 1))}) (print \"Factorial:\" r)",
     "Factorial: 120\n")
tree("RUN-015", "Nested loops",
     "(let i 1) (while (<= i 2) {(let j 1) (while (<= j 2) {(print i j) (= j (+ j 1))}) (= i (+ i 1))})",
     "1 1\n1 2\n2 1\n2 2\n")
tree("RUN-016", "Shadowing ends with the block", "(let x 10) {(let x 20) (print x)} (print x)", "20\n10\n")
tree("RUN-017", "Assignment updates the outer variable", "(let x 10) {(= x (+ x 5))} (print x)", "15\n")
tree("RUN-018", "Assignment updates the nearest declaration",
     "(let x 1) {(let x 2) {(= x 3)} (print x)} (print x)", "3\n1\n")
tree("RUN-019", "Initializer reads the outer variable",
     "(let x 1) {(let x (+ x 1)) (print x)} (print x)", "2\n1\n")
tree("RUN-020", "Fresh scope for every iteration",
     "(let i 0) (while (< i 3) {(let t (* i 10)) (print t) (= i (+ i 1))})", "0\n10\n20\n")
tree("RUN-021", "Names are case-sensitive", "(let score 80) (let Score 90) (print score Score)", "80 90\n")
tree("RUN-022", "Empty program", "")
tree("RUN-023", "Many variables in one scope",
     " ".join(f"(let v{i} {i})" for i in range(200)) + " (print v0 v99 v199)", "0 99 199\n")
tree("RUN-024", "Errors in skipped code are not reported",
     "(if 0 {(= missing 1)}) (while 0 {(print (/ 1 0))}) (print 1)", "1\n")

# Runtime errors
tree("RTE-001", "Division by zero points to the operator", "(print 1)\n(print (/ 10 0))", "1\n",
     (2, 9, "Runtime error: division by zero."))
tree("RTE-002", "Undeclared variable", "(print missing)", "",
     (1, 8, "Runtime error: undeclared variable 'missing'."))
tree("RTE-003", "Assignment to an undeclared variable", "(= counter 1)", "",
     (1, 4, "Runtime error: undeclared variable 'counter'."))
tree("RTE-004", "Duplicate declaration", "(let x 10)\n(let x 20)", "",
     (2, 6, "Runtime error: variable 'x' is already declared in this scope."))
tree("RTE-005", "Variable unavailable after its block", "{(let x 1)}\n(print x)", "",
     (2, 8, "Runtime error: undeclared variable 'x'."))
tree("RTE-006", "Initializer cannot read its own name", "(let x x)", "",
     (1, 8, "Runtime error: undeclared variable 'x'."))
tree("RTE-007", "Non-finite result", f"(let x 1{'0' * 200})\n(print (* x x))", "",
     (2, 9, "Runtime error: result outside double range."))
tree("RTE-008", "A failing item prints no partial line", '(print "Result:" (/ 1 0))', "",
     (1, 19, "Runtime error: division by zero."))
tree("RTE-009", "Zero over zero is a division by zero", "(print (/ 0 (- 0)))", "",
     (1, 9, "Runtime error: division by zero."))

# Limits. The two infinite loops stop only because of the step limit.
tree("LIM-001", "Infinite empty loop", "(while 1 {})", "",
     (1, 8, "Resource-limit error: execution-step limit of 1000 reached."), steps=1000)
# After let and while, conditions take the odd steps, so step 1001 is a condition.
tree("LIM-002", "Infinite loop with a body", "(let i 0) (while 1 {(= i (+ i 1))})", "",
     (1, 18, "Resource-limit error: execution-step limit of 1000 reached."), steps=1000)
counted = "(let i 0) (while (< i 3) {(= i (+ i 1))}) {(print i)}"
# let 1, while 1, four conditions, three assignments, block 1, print 1
tree("LIM-003", "Documented step count", counted, "3\n11 steps\n", steps=11, mode="steps")
tree("LIM-004", "One step short of completion", counted, "10 steps\n",
     (1, 44, "Resource-limit error: execution-step limit of 10 reached."), steps=10, mode="steps")


def chain(operators):
    return "(print " + "(+ " * operators + "1" + " 1)" * operators + ")"


tree("LIM-005", "Deepest accepted expression", chain(999), "1000\n")
tree("LIM-006", "Expression beyond the nesting limit", chain(1000), "",
     (1, 8 + 3 * 1000, "Resource-limit error: nesting limit of 1000 exceeded."))
tree("LIM-007", "Deepest accepted blocks", "{" * 1000 + "}" * 1000)
tree("LIM-008", "Blocks beyond the nesting limit", "{" * 1001 + "}" * 1001, "",
     (1, 1001, "Resource-limit error: nesting limit of 1000 exceeded."))

# Fail every runtime allocation once: 5 variable-stack growths and 1 print buffer.
tree("LIM-009", "Clean up after each failed runtime allocation",
     " ".join(f"(let v{i} {i})" for i in range(200)) + ' (print "sum" (+ v1 v2))', "6\n", mode="memory")


# Command line
def cli(key, purpose, args, code, out="", err="", source=None):
    check(key, purpose, ["./minilang", *args], source, code, out, err)


def program(name, source):
    path = folder / name
    path.write_text(source)
    return str(path)


help_text = """Usage: minilang [option] program.ml

Run a program:
  minilang program.ml       Parse and execute the program
  --max-steps N             Stop after N execution steps (default 10000000)

Inspect a program without running it:
  --check                   Report lexical and syntax errors only
  --tokens                  Display the tokens
  --ast                     Display the abstract syntax tree

Other:
  --help                    Display this help
  --                        End of options, for a file name that starts with -

Examples, from the repository root:
  ./minilang examples/factorial.ml
  ./minilang --max-steps 1000 examples/errors/resource_limit.ml
"""
cli("CLI-001", "Exact help text on stdout", ["--help"], 0, help_text)
not_a_limit = "the step limit must be a whole number above 0, not "
for number, (purpose, args, message) in enumerate([
    ("No arguments", [], "missing source file"),
    ("Unknown option", ["--fast", "a.ml"], "unknown option '--fast'"),
    ("Two modes", ["--ast", "--check", "a.ml"], "only one mode is allowed, remove '--check'"),
    ("Two files", ["a.ml", "b.ml"], "only one source file is allowed, remove 'b.ml'"),
    ("Missing step limit", ["--max-steps"], "missing step count after '--max-steps'"),
    ("Zero step limit", ["--max-steps", "0", "a.ml"], not_a_limit + "'0'"),
    ("Negative step limit", ["--max-steps", "-5", "a.ml"], not_a_limit + "'-5'"),
    ("Step limit with a suffix", ["--max-steps", "10k", "a.ml"], not_a_limit + "'10k'"),
    ("Step limit out of range", ["--max-steps", "9" * 30, "a.ml"],
     not_a_limit + f"'{'9' * 30}'"),
    ("Step limit without execution", ["--check", "--max-steps", "5", "a.ml"],
     "this mode does not run the program, remove '--max-steps'"),
], 2):
    cli(f"CLI-{number:03}", purpose, args, 1,
        err=f"minilang: {message}.\nTry 'minilang --help' for usage.\n")
missing = str(folder / "no-such-file.ml")
cli("CLI-012", "Missing source file", [missing], 1, err=f"{missing}: File error: could not open file.\n")
text = 'print("early");\n@'
bad = program("CLI-013.ml", text)
cli("CLI-013", "A lexical error prevents execution", [bad], 1,
    err=f"{bad}:2:1: Lexical error: unexpected character '@'.\n    2 | @\n      | ^\n", source=text)
cli("CLI-014", "A single dash starts an option, not a file name", ["-ast"], 1,
    err="minilang: unknown option '-ast'.\nTry 'minilang --help' for usage.\n")
text = "\n" * 11 + "\tlet x = 1 / 0;"
tabbed = program("CLI-015.ml", text)
cli("CLI-015", "Line number and caret align on a tabbed line", [tabbed], 1,
    err=f"{tabbed}:12:12: Runtime error: division by zero.\n"
        "   12 | \tlet x = 1 / 0;\n      | \t          ^\n", source=text)


def terminal(key, purpose, env, colored):
    """Give the CLI a pseudo-terminal as stderr and look for color codes."""
    master, slave = os.openpty()
    command = ["./minilang", bad]
    base = {k: v for k, v in os.environ.items() if k not in ("NO_COLOR", "TERM")}
    proc = subprocess.run(command, stdout=subprocess.PIPE, stderr=slave, env={**base, **env}, text=True)
    # Read before closing the slave, because macOS discards unread output on close.
    # The program has exited, so a short silence means that everything has arrived.
    received = b""
    while select.select([master], [], [], 0.2)[0]:
        received += os.read(master, 4096)
    os.close(slave)
    os.close(master)
    proc.stderr = received.decode().replace("\r\n", "\n")
    red, reset = ("\033[31m", "\033[0m") if colored else ("", "")
    err = (f"{bad}:2:1: {red}Lexical error:{reset} unexpected character '@'.\n"
           f"    2 | @\n      | {red}^{reset}\n")
    passed = (proc.returncode, proc.stdout, proc.stderr) == (1, "", err)
    record(key, purpose, command, 'print("early");\n@', dict(exit=1, stdout="", stderr=err), proc, passed)


if hasattr(os, "openpty"):
    terminal("CLI-016", "Color on an interactive terminal", {"TERM": "xterm"}, True)
    terminal("CLI-017", "NO_COLOR turns color off", {"TERM": "xterm", "NO_COLOR": "1"}, False)
    terminal("CLI-018", "A dumb terminal gets no color", {"TERM": "dumb"}, False)

# Run the examples exactly as the help text prints them.
shown = [line.split()[1:] for line in help_text.splitlines() if line.startswith("  ./minilang")]
factorial, limit = Path("examples/factorial"), Path("examples/errors/resource_limit")
cli("CLI-019", "First help example", shown[0], 0, factorial.with_suffix(".out").read_text())
cli("CLI-020", "Second help example", shown[1], 1, limit.with_suffix(".out").read_text(),
    limit.with_suffix(".err").read_text())

cli("CLI-021", "A file name after -- may start with a dash", ["--", "-missing.ml"], 1,
    err="-missing.ml: File error: could not open file.\n")
cli("CLI-022", "Options still work before --", ["--tokens", "--", program("CLI-022.ml", "")], 0,
    "Line     Column   Type           Value\n1        1        EOF\n")
cli("CLI-023", "Everything after -- is a file name", ["--", "--help"], 1,
    err="--help: File error: could not open file.\n")
cli("CLI-024", "-- alone names no file", ["--"], 1,
    err="minilang: missing source file.\nTry 'minilang --help' for usage.\n")


# Real source files through the lexer, parser and runtime
def e2e(key, purpose, source, out="", error=None, args=()):
    """error is (line, column, text), as in tree()."""
    path = program(key + ".ml", source)
    err = f"{path}:{error[0]}:{error[1]}: {error[2]}\n..." if error else ""
    cli(key, purpose, [*args, path], int(bool(error)), out, err, source)


e2e("E2E-001", "Factorial", """let n = 5;
let result = 1;
while (n > 1) {
    result = result * n;
    n = n - 1;
}
print("Factorial:", result);
""", "Factorial: 120\n")
e2e("E2E-002", "Precedence, grouping and associativity",
    "print(2 + 3 * 4); print((2 + 3) * 4); print(20 - 5 - 3); print(7 / 2); print(-2 * -3, !0 + 1);",
    "14\n20\n12\n3.5\n6 2\n")
e2e("E2E-003", "Short circuit avoids a division by zero", """let x = 0;
if (x != 0 && 10 / x > 2) {
    print("Condition satisfied");
} else {
    print("Division avoided");
}
""", "Division avoided\n")
e2e("E2E-004", "Shadowing and outer assignment",
    "let x = 10; { let x = x + 1; print(x); } { x = x + 5; } print(x);", "11\n15\n")
e2e("E2E-005", "Nested loops and conditionals", """let i = 1;
while (i <= 3) {
    let j = 1;
    while (j <= i) {
        if (i == j) { print("end", i, j); } else { print(i, j); }
        j = j + 1;
    }
    i = i + 1;
}
""", "end 1 1\n2 1\nend 2 2\n3 1\n3 2\nend 3 3\n")
e2e("E2E-006", "Comments, escapes and an empty program", "// only a comment\n")
e2e("E2E-007", "A syntax error prevents all output", 'print("early");\nlet x = ;\n', "",
    (2, 9, "Syntax error: expected an expression."))
e2e("E2E-008", "Runtime error position", "let x = 1;\nlet y = 0;\nprint(x);\nprint(x / y);\n", "1\n",
    (4, 9, "Runtime error: division by zero."))
e2e("E2E-009", "Step limit stops an infinite loop", "while (1) {\n}\n", "",
    (1, 8, "Resource-limit error: execution-step limit of 500 reached."), ["--max-steps", "500"])
e2e("E2E-010", "Check accepts runtime errors without executing", "print(1 / 0); missing = 1;", args=["--check"])
e2e("E2E-011", "Deepest parsed program stays below the runtime limit",
    "{" * 128 + "print(" + "1+" * 128 + "1);" + "}" * 128, "129\n")
e2e("E2E-012", "The parser rejects deeper expressions", "print(" + "1+" * 129 + "1);", "",
    (1, 7 + 2 * 128 + 1, "Resource-limit error: expression nesting limit exceeded."))

report = Path("build/runtime-results.json")
failed = sum(r["status"] == "FAIL" for r in results)
report.write_text(json.dumps(dict(total=len(results), failed=failed, passed=len(results) - failed,
                                  cases=results), indent=2) + "\n")
print(f"{len(results) - failed}/{len(results)} passed. Report: {report}")
sys.exit(int(bool(failed)))
