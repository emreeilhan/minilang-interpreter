# Testing and integration

## What two braces change

Run `make -B test` from the repository root to build and test the interpreter. Save the three lines from the architecture section as `count.ml` in the same directory. Run both commands, replace only the last line with `print(i);` and run them again.

~~~sh
./minilang --max-steps 11 count.ml
./minilang --max-steps 10 count.ml
~~~

| Last line | Tokens incl. EOF | AST nodes | Steps to finish | Result at limit 10 |
| --- | ---: | ---: | ---: | --- |
| `{ print(i); }` | 27 | 15 | 11 | Error at line 3, column 3 |
| `print(i);` | 25 | 14 | 10 | Prints `3` and exits with 0 |

Both versions printed `3` at limit 11. We read the [counters](../../tools/bench.c) with `./build/bench count.ml 1 1`. The declaration, `while` statement, four condition checks and three assignments cost nine steps. At limit 10 the block took the last step, so the program exited with status 1 and no output on stdout. Without braces, `print` used that last step.

## Coverage and results

At [f0f5684](https://github.com/emreeilhan/minilang-interpreter/commit/f0f5684d5a6c8aac8af31bd2aea04dd296b63e1a), all 281 cases passed without skips in two clean macOS arm64 builds. We used GCC 16.2 at `-O2` and Apple Clang 21 at `-O1` with AddressSanitizer and UndefinedBehaviorSanitizer.

Section 9 of the project brief asks for at least 30 cases. The table compares its suggested distribution with selected groups from the [front-end](../../tests/frontend.py) and [runtime](../../tests/runtime.py) suites.

| Test category | Minimum | Cases in selected groups |
| --- | ---: | --- |
| Valid lexical inputs | 5 | 19 LEX |
| Parsing and AST structure | 5 | 19 PAR and 10 AST |
| Correct execution | 10 | 24 RUN |
| Invalid inputs and errors | 10 | 23 SYN, 9 RTE, LIM-001 and LIM-002 |

Each [example](../../tests/examples.py) places a valid `print` before the error and exits with status 1. Only the runtime case reaches that first `print`. The failing statement writes nothing.

| Test | First error | Standard output |
| --- | --- | --- |
| [EXA-010](../../examples/errors/lexical.ml) | Lexical error at `@` | None |
| [EXA-011](../../examples/errors/syntax.ml) | Syntax error from a missing semicolon | None |
| [EXA-012](../../examples/errors/runtime.ml) | Runtime error on division by zero | `Total cost: 120` |

The five `build/*-results.json` files cover front end (134), runtime and CLI (78), examples (13), benchmark (21) and analysis (35). Chart test ANA-021 requires Matplotlib 3.7 or newer.
