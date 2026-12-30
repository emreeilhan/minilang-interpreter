# MiniLang Interpreter

MiniLang is a command-line interpreter written in C11 for CS3005 Systems Programming.
It reads a source file, turns it into tokens, builds an abstract syntax tree (AST)
and executes the tree. You can inspect the tokens or tree without running the program.

## Build and run

Use a C11 compiler and Make. From the project root, run

~~~sh
make
./minilang examples/arithmetic.ml
~~~

The example prints several expressions. Look for `a + b * 2 = 22` and
`(a + b) * 2 = 34` to see how parentheses change the result.

| To explore | Start here |
| --- | --- |
| Syntax, operators, scope and limits | [Language guide](docs/language-guide.md) |
| Eight sample programs and five error cases | [Examples and expected output](examples/README.md) |
| Architecture, design decisions, testing and findings | [Technical report (PDF)](docs/report/MiniLang-Technical-Report.pdf) |
| Interfaces and memory ownership | [Module contracts](docs/module-contracts.md) |
| Experiment setup and measurements | [Method](experiments/README.md) and [results](experiments/results/summary.md) |

## Command line

| Command | Behavior |
| --- | --- |
| `./minilang program.ml` | Parse and run the program |
| `./minilang --tokens program.ml` | List tokens, original lexemes and positions, ending with EOF |
| `./minilang --ast program.ml` | Print the tree without executing it |
| `./minilang --check program.ml` | Check the whole file for lexical and syntax errors |
| `./minilang --max-steps N program.ml` | Limit execution to N steps (default 10,000,000) |
| `./minilang --help` | Show usage and examples |

Use `--` before a filename starting with a dash, as in
`./minilang --check -- -name.ml`. Output goes to stdout and errors to stderr.
The exit code is 0 on success and 1 on error.

A successful `--check` is silent. It cannot detect division by zero because it
never evaluates expressions. Try both commands on the same file.

~~~sh
./minilang --check examples/errors/runtime.ml
./minilang examples/errors/runtime.ml
~~~

Execution prints `Total cost: 120` before stopping at the division.

~~~text
examples/errors/runtime.ml:5:30: Runtime error: division by zero.
    5 | print("Cost per item:", cost / items);
      |                              ^
~~~

The category and caret appear in red on an interactive terminal. Redirecting
stderr or setting `NO_COLOR` or `TERM=dumb` disables color.

For a contrasting example, try `./minilang examples/errors/syntax.ml`. The
missing semicolon prevents the entire file from executing, including the
valid print statement before the error.

## Reading the AST

~~~sh
printf 'print(2 + 3 * 4);\n' > example.ml
./minilang --ast example.ml
./minilang example.ml
~~~

~~~text
Program
  Print
    Binary PLUS
      Number 2
      Binary STAR
        Number 3
        Number 4
~~~

Each level adds two spaces. The left child of `PLUS` is 2 and the right child
is the entire product, so the program prints 14. Change the expression to
`(2 + 3) * 4` and run both commands again. Now `STAR` is above `PLUS` and
the result is 20.

## Parsing

The [parser](src/parser.c) uses recursive descent for statements and precedence
climbing for expressions. Binary operators associate to the left, so
`20 - 5 - 3` groups as `(20 - 5) - 3`. Prefix operators associate to the right.

The parser accepts up to 128 nested blocks and, independently, 128 levels
along an expression path. Each grouping pair, unary operator or binary operator
adds one level. Leaves have depth zero. The delimiters of a print list or
condition do not count as grouping. Sequential statements do not increase depth.

The reader accepts up to 1 MiB (1,048,576 bytes) by default. Its buffer grows
as needed. The limit applies to source bytes, not total memory use. To try a
2 MiB limit and then restore the default, run

~~~sh
make -B test CPPFLAGS=-DSOURCE_LIMIT=2097152
make -B test
~~~

## Tests

Use Python 3.8+ for the test runners and Matplotlib 3.7+ for the charts.
Run `make -B test` with default limits for full coverage. Without a compatible
Matplotlib, the chart test is skipped. Each suite writes a JSON report under
`build/` named after the suite, for example `build/frontend-results.json`.

| Suite | What it checks |
| --- | --- |
| [frontend](tests/frontend.py) | Source boundaries, tokens, parser, tree structure and cleanup |
| [runtime](tests/runtime.py) | Execution, errors, limits, command line and end-to-end behavior |
| [examples](tests/examples.py) | Exit status, stdout and stderr for every example, with a 10-second timeout |
| [benchmark](tests/benchmark.py) | Generated workloads, counts, arguments and protection of existing results |
| [analysis](tests/analysis.py) | Statistics against hand calculations, input validation and charts |

PAR-018 checks all 144 ordered pairs of binary operators. REF-001 through
REF-010 compare 5,000 trees with an independent [shunting-yard implementation](tests/expression_reference.py)
using seed 44. Inspect the first batch after running the tests with
`./build/test_parser tree build/cases/REF-001.ml`.

The [runtime probe](tests/runtime.c) reads trees directly to isolate execution
from parsing. For example, it reads `(let x (+ 1 2))` for the declaration
`let x = 1 + 2;`. The lexer still supplies the tokens, so diagnostic positions
refer to the tree file. End-to-end cases run the original MiniLang source through
the complete interpreter.

### Allocation checks and CI

[Allocation hooks](tests/alloc_hooks.c) force failures at successive allocation
points and check that cleanup leaves no live blocks. CI runs GCC, Clang and
a Clang build with AddressSanitizer and UndefinedBehaviorSanitizer.

To repeat the sanitizer build locally, run

~~~sh
make -B test CC=clang CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all'
~~~

## Benchmarks

Run a fresh trial and generate tables and charts from it with

~~~sh
make bench OUT=build/recheck
make results OUT=build/recheck
~~~

Experiment A increases the number of assignments. Experiment B runs a fixed
loop body for more iterations. Each trial records raw timings and environment
details before the analysis computes medians and interquartile ranges.
When running from an unpacked submission without Git history, expect a
warning about the missing commit ID.

Reusing this path replaces the trial under `build/`. The recorded measurements
in [experiments/results](experiments/results/) stay separate.

## Team and releases

- **Emre İlhan** developed the source reader, lexer, parser, AST, token and tree
  displays, frontend tests and language guide.
- **Ufuk Şahin** developed the runtime, environment, CLI, examples, runtime tests,
  benchmarks and analysis scripts.

Both teammates reviewed changes, agreed on interfaces, tested integration,
analyzed measurements and wrote the report. Changes to `main` require a pull
request and teammate approval. When a release PR updates `VERSION` on `main`,
GitHub Actions tags the merged commit.
