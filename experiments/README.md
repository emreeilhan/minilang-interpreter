# Experiments

**Question.** How do source-program size and executed workload affect the time spent
in lexical analysis, parsing and execution?

This plan was fixed on 23 December 2026, before the final data was collected. Do not
change it to fit the results.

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
- Some cleanup belongs to a stage and is timed with it. See the table below.
- Every measurement is a new process. It runs one warm-up round that is not recorded.
- Each round visits all six conditions once in a shuffled order with a fixed seed, so
  gradual changes such as heating do not favor one size.
- Before timing, the runner checks the output of every program. During timing it
  checks the three counts. It stops on any mismatch.

### Memory work inside and outside the timed intervals

| Stage | Timed | Not timed |
| --- | --- | --- |
| Lexing | Allocating tokens and decoded strings. Growing the token array, which can copy it and release the old block. | Freeing the finished token list |
| Parsing | Allocating nodes and copying names and strings | Freeing the finished tree |
| Execution | Growing the variable array and freeing it at the end of every execution. Allocating and freeing the value buffer of the final `print`. | Nothing else is allocated |

All results of a stage stay in memory until its interval has ended. The execution
cleanup is part of running a program and happens once per execution, not once per loop
iteration. Each interval also contains the cost of one clock call.

## Analysis

The final data uses 10 runs per condition. For each condition and stage, report the
**median** time for one program and the **interquartile range** (IQR), the distance
between the 25th and 75th percentiles. Both are robust against single slow runs caused
by other processes. Compute the percentiles with linear interpolation, as in
`statistics.quantiles(times, n=4, method="inclusive")`. Do not remove outliers.

## Final data

The final data is in [results/](results/README.md), together with the findings. It was
collected once with `make -B bench RUNS=10 OUT=experiments/results`. A later
[supplementary check](supplementary/README.md) of the repetitions is kept separately.

## Analyze the existing results

This makes the tables and charts again from the final data, without measuring anything:

~~~sh
make results OUT=experiments/results
~~~

## Run the experiment again

New measurements go to a separate folder, which Git ignores:

~~~sh
make -B bench RUNS=10 OUT=build/recheck
make results OUT=build/recheck
~~~

`OUT=experiments/results` does not start new measurements. The runner refuses to start if
the folder already holds `raw.csv` or `environment.json`, so the final data cannot be
replaced by accident. Without `OUT`, results go to `build/experiments`. Only folders under
`build/` replace earlier results. The runner checks the real location of the
folder and refuses links in place of `programs/` or any file it writes, so results
elsewhere cannot be replaced either. `modified_files` in `environment.json` tells whether
the checkout had uncommitted changes.

| File | Content |
| --- | --- |
| `raw.csv` | One row per measurement. Times are nanoseconds for all repetitions together. |
| `environment.json` | Computer, compiler, flags, commit, run count and seed |
| `programs/` | The generated MiniLang sources |

Keep every row, including slow ones. `position` is the place of a measurement within
its round.

## Tables and charts

[analyze.py](analyze.py) first checks that every condition has all its runs, and that
repetitions, counts, source sizes and positions match the plan. It stops without
writing anything if a measurement is missing, repeated or malformed, or if one of the
input or output files is a link. It never changes `raw.csv` or `environment.json`, and
running it again replaces only its own files. Missing details about the computer or the
compiler appear as a note in `summary.md`.

| File | Content |
| --- | --- |
| `summary.md` | Tables of median, IQR and growth for both experiments, the counts and the environment |
| `summary.csv` | The same statistics in nanoseconds for one program, plus quartiles, minimum and maximum |
| `experiment-a.png`, `experiment-b.png` | Median time by size on logarithmic axes. Linear growth is parallel to the dotted line. |
| `variation.png` | Every run and the IQR relative to the median of its condition |

**Growth** divides a median by the median of the next smaller size. The sizes differ by
a factor of ten, so linear growth gives about 10 and a constant time gives about 1.

The charts need [Matplotlib](https://matplotlib.org) 3.7 or newer, for example from
`python3 -m pip install matplotlib`. The version is checked before anything is written.
The tables need only Python. Run `analyze.py` with `--tables-only` to write them without
the charts.
