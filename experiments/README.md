# Experiments

**Question.** How do source-program size and executed workload affect the time spent
in lexical analysis, parsing and execution?

This is the plan. Agree on it before collecting the final data, and do not change it
to fit the results.

## Hypotheses

- **A, source size.** Lexing, parsing and execution times all grow roughly linearly,
  because each extra statement adds the same number of tokens, nodes and steps.
- **B, loop workload.** Execution time grows roughly linearly with the iteration
  count. Lexing and parsing times stay nearly constant, because the loop body is
  parsed once and its tree is executed repeatedly.

## Design

| | Experiment A | Experiment B |
| --- | --- | --- |
| Independent variable | 100, 1,000 or 10,000 assignments `x = x + 1;` | 1,000, 10,000 or 100,000 loop iterations |
| Kept constant | Variable name, statement form, one `print` at the end | Source text except for the digits of the limit |
| Expected tokens | 6n + 11 | 36 |
| Expected AST nodes | 4n + 5 | 20 |
| Expected steps | n + 2 | 3n + 5 |

**Measured outcomes.** Lexing, parsing and execution time, plus the token, AST node
and step counts.

**Controls.** Use one computer, one binary and one set of compiler flags for all
runs. Close other programs, connect a laptop to power and do not use the computer
during a run. The runner records the processor, system, compiler, flags and commit.

## Timing method

- [bench.c](../tools/bench.c) times each stage separately with a monotonic clock.
  File reading, freeing results and writing measurements are outside the intervals.
  Execution includes the single `print` at the end, which goes to a temporary file.
- Short stages are repeated inside a single interval. In A, 100 assignments are
  processed 100 times and 10,000 assignments once, so every measurement covers the same
  number of statements. In B, scanning and parsing take about a microsecond, so they
  repeat 1,000 times in every condition. Execution repeats 100, 10 or 1 times and
  always covers 100,000 iterations.
- To get the time for one program, divide `lex_ns` and `parse_ns` by `front_repeats`
  and `execute_ns` by `execute_repeats`.
- Every measurement is a new process. It runs one warm-up round that is not recorded.
- Each round visits all six conditions once in a shuffled order with a fixed seed, so
  gradual changes such as heating do not favor one size.
- Before timing, the runner checks the output of every program. During timing it
  checks the three counts. It stops on any mismatch.

## Collect the data

~~~sh
make -B bench RUNS=10 OUT=experiments/results
~~~

At least five runs per condition are required. Without `OUT`, results go to
`build/experiments`, which Git ignores. Use that for trials. Commit your changes
first, so that `modified_files` is false in the final data.

| File | Content |
| --- | --- |
| `raw.csv` | One row per measurement. Times are nanoseconds for all repetitions together. |
| `environment.json` | Computer, compiler, flags, commit, run count and seed |
| `programs/` | The generated MiniLang sources |

Keep every row, including slow ones. `position` is the place of a measurement within
its round.
