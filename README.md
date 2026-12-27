# MiniLang Interpreter

The CS3005 Systems Programming term project is to build a command-line interpreter for MiniLang in C. The lexer turns a source file into tokens, the parser builds an abstract syntax tree (AST), and the interpreter executes the AST.

Start with the [MiniLang language guide](docs/language-guide.md) to run a first
program and explore operators, scope, output and limits.

The [technical report](docs/report/MiniLang-Technical-Report.pdf) explains the
architecture, design decisions, tests, experiments and limitations.

## Team responsibilities

| Owner | Development | Testing and report |
| --- | --- | --- |
| Emre İlhan | File reading, lexer, token representation, parser, AST, and `--tokens` and `--ast` output | Lexer and parser tests. Report sections on tokens, grammar, and AST design. |
| Ufuk Şahin | Runtime environment, scope, variable management, AST execution, `print`, execution-step limit, and CLI | Runtime and limit tests, benchmark runner, and raw measurements. Report sections on scope and execution. |
| Both | Module interfaces, memory ownership, error format, and integration | Review each other's changes, run end-to-end tests, plan and analyze the performance experiments, and prepare the demo. |

The [module contracts](docs/module-contracts.md) define the interfaces shared by the lexer, parser, CLI, and runtime.

## Contributing

Changes to `main` need a pull request and one teammate’s approval. Link merged PRs in the contribution record.

## Releases

Add or update the root `VERSION` file in the release PR. When that change reaches `main`, GitHub Actions tags the merged commit. For example, `0.1.0` produces `v0.1.0`. Use a new version for each release.

## Command line

| Command | Behavior |
| --- | --- |
| `minilang program.ml` | Parse and execute the program |
| `minilang --tokens program.ml` | Display the tokens |
| `minilang --ast program.ml` | Display the abstract syntax tree |
| `minilang --check program.ml` | Check lexical and syntactic validity |
| `minilang --max-steps N program.ml` | Execute at most N steps. The default is 10,000,000. |
| `minilang --help` | Display usage |

Exit status is 0 on success and 1 on any error. Program output goes to stdout
and errors go to stderr. An argument that starts with `-` is an option, so a mistyped
option such as `-ast` is reported instead of being opened as a file. Put `--` before a
file name that starts with `-`, for example `minilang --check -- -name.ml`.

A source error shows its category, position and line:

~~~text
examples/errors/runtime.ml:5:30: Runtime error: division by zero.
    5 | print("Cost per item:", cost / items);
      |                              ^
~~~

The category and caret are red when stderr is an interactive terminal. Redirected
output never contains color codes. Set `NO_COLOR` or `TERM=dumb` to turn color off.

## Examples

[examples](examples/README.md) contains the eight demonstration programs and one
program for each error category. `make test` runs them through
[tests/examples.py](tests/examples.py), which compares exit status, stdout and stderr
with the expected files and writes **build/examples-results.json**. A program that runs
longer than 10 seconds fails. A program without a test case is listed in the report and
fails the run.

## Frontend development

Run these commands from the repository root with a C11 compiler and Make.

~~~sh
make
make test
printf 'let x = 10;\nprint(x + 5);\n' > build/example.ml
./minilang --tokens build/example.ml
./minilang --check build/example.ml
./minilang --ast build/example.ml
~~~

The `--tokens` mode prints original
lexemes and one EOF row after successful scanning. In string listings, raw
tabs appear as `\t` and other ASCII control bytes as `\xHH`. Source escapes and
decoded string values are unchanged. String tokens also store the
decoded bytes for the parser. The first error goes to stderr with exit status 1.
`--check` builds the complete AST and exits silently on success. It never
evaluates expressions or executes statements. Undeclared variables and
division by zero are runtime concerns.

### Reading the AST

`--ast` displays the complete tree without running the program. Each level
adds two spaces. For example, `print(2 + 3 * 4);` produces

~~~text
Program
  Print
    Binary PLUS
      Number 2
      Binary STAR
        Number 3
        Number 4
~~~

The first child of a binary operator is its left operand. Here the right
operand of `PLUS` is the entire product. An `If` lists its condition first,
then `Then Block` and, when present, `Else Block`. A `While` lists its
condition followed by its body. Empty blocks still have a label.

In the following loop, the assignment runs on every iteration. The print
statement runs only when `i` reaches 1.

~~~text
let i = 2;
while (i) {
    if (i == 1) {
        print("last");
    }
    i = i - 1;
}
~~~

In the tree, `Assignment i` and `If` share the same indentation. Only
`Print` sits inside `Then Block`.

~~~text
Program
  Declaration i
    Number 2
  While
    Variable i
    Block
      If
        Binary EQUAL
          Variable i
          Number 1
        Then Block
          Print
            String "last"
      Assignment i
        Binary MINUS
          Variable i
          Number 1
~~~

### Parsing

The [hand-written parser](src/parser.c) uses recursive descent for statements
and precedence climbing for expressions. It supports initialized declarations,
assignment statements, print lists, standalone blocks, if/else and while.
Conditions require parentheses and control-flow bodies require braces.
Strings can appear directly in print lists only.

From tightest to loosest, the levels are parentheses, unary `+ - !`,
`* /`, `+ -`, `< <= > >=`, `== !=`, `&&`, and `||`. Prefix operators
associate to the right. Binary operators associate to the left, including
comparisons. For example, `20 - 5 - 3` groups as `(20 - 5) - 3`.

The parser accepts up to 128 nested blocks and, independently, 128 levels
along any expression path. Each grouping pair, unary operator or binary
operator adds one level. Leaves have depth zero. The delimiters of a print
list or condition do not count as grouping. Excess depth is a resource-limit
error. Sequential statements do not increase nesting.

### Source size and storage

The default maximum is 1 MiB (1,048,576 bytes), inclusive. The assignment's
10,000-update example with LF endings uses 110,021 bytes for the declaration,
10,000 lines of x = x + 1; and the final print. The default leaves room for
longer identifiers and comments while bounding token storage. A file made
entirely of semicolons can produce one token per byte plus EOF. The byte limit
does not represent total interpreter memory use.

The reader starts with a 4 KiB payload buffer or the configured limit, whichever
is smaller. It doubles capacity as needed up to the limit. One extra byte detects
oversized input without loading the rest of the file. At EOF this space holds
the NUL terminator. Binary reads preserve byte offsets. CR, LF and CRLF each count as one line break.

For a different byte limit, rebuild all targets, for example with
~~~sh
make -B test CPPFLAGS=-DSOURCE_LIMIT=2097152
~~~
Run make -B test without the override to restore defaults. The lexer uses the
standard C numeric locale. Free the token list before releasing the source.

### Frontend test report

Run **make test** with Python 3.8+ installed. The interpreter and the test
probes are C11 programs. Python checks the exit code, stdout and stderr of
each case. Memory probe counts are checked against a minimum of 100. The frontend
probe checks decoded values,
spans, source bytes and cleanup that the token listing cannot show.

- [Case definitions](tests/frontend.py) include stable IDs and purposes.
- Each run writes inputs under **build/cases/** and results to
  **build/frontend-results.json**. The missing-file case deliberately has no input file.
- Long values are summarized by byte count and SHA-256 after comparison.
- Cases too large for a custom limit are marked SKIP, except reader tests that
  explicitly check rejection. Use the default limit for full coverage.

### Reproducing precedence checks

Run `make -B test` with the default source limit. Case PAR-018 checks all
144 ordered pairs of binary operators. REF-001 through REF-010 use
[an independent shunting-yard implementation](tests/expression_reference.py)
to build expected trees for 5,000 expressions. The generator starts from
seed 44 and writes 500 statements per input file. Each statement takes one
line. The test compares tree structure without evaluating expressions.

For example, run `./build/test_parser tree build/cases/REF-001.ml` to
inspect the first batch. On a mismatch, the test runner prints the first
differing line, its expression and both trees.

The shared diagnostic printer takes a path, diagnostic and optional source
buffer. It prints the line number, a bounded excerpt and a caret for source errors, preserves
tabs and replaces non-printable or non-ASCII bytes with dots for byte alignment.

### Allocation checks and CI

The memory probe is part of `make test`. `build/test_memory` and
`build/test_runtime` redirect project calls to malloc, realloc and free through
the wrappers in [alloc_hooks.c](tests/alloc_hooks.c). The memory probe
counts live blocks for a complete print statement, an unterminated string
and a syntax error after a partially built program.
After each baseline run it repeats the case once per allocation, forcing that
call to fail. Each failure must produce a resource-limit diagnostic and leave
zero live blocks after cleanup. The report records the number of failure
points in each probe's stdout. The probe uses the real lexer and parser.

GitHub Actions runs the suite for pull requests (including stacked PRs) and
pushes to main. Jobs cover GCC, Clang and Clang with AddressSanitizer and
UndefinedBehaviorSanitizer on Linux. To repeat the sanitizer build locally:

~~~sh
make -B test CC=clang CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all'
~~~

## Runtime tests

`make test` also runs [tests/runtime.py](tests/runtime.py) and writes
**build/runtime-results.json** with the input, expected result, actual result and
status of each case. RUN cases execute correctly, RTE cases check runtime errors,
LIM cases check limits and cleanup, CLI cases check the command line and E2E cases
run MiniLang source files through the lexer, parser and runtime.

The RUN, RTE and LIM cases test the runtime without the parser. [tests/runtime.c](tests/runtime.c) reads
trees in a prefix notation, such as `(let x (+ 1 2))` for `let x = 1 + 2;`. The
MiniLang lexer supplies the tokens, so error positions refer to the tree file.

## Benchmarks

`make bench` generates the programs for both experiments and records raw timings in
**build/experiments**. The [experiment plan](experiments/README.md) explains the
hypotheses, controls and timing method. `make test` performs one round to check the
generated programs, their output and their token, node and step counts. It then
checks argument handling and that existing results are never replaced, and writes
**build/benchmark-results.json**.

`make results` turns recorded data into summary tables and charts.
[tests/analysis.py](tests/analysis.py) checks the statistics against values calculated by
hand and writes **build/analysis-results.json**. Its chart case is marked SKIP when
Matplotlib is not installed or older than 3.7.
