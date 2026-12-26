# MiniLang experimental findings

## Question and hypotheses

A MiniLang program can become larger in two ways. Its source text can grow, or its loops can run more often. We asked how source size and executed workload affect the time spent in lexical analysis, parsing and execution. The [plan](../../experiments/README.md) and its hypotheses were fixed before the final data was collected.

- **Experiment A, source size.** All three stages grow roughly linearly, because each additional statement adds the same number of tokens, tree nodes and execution steps.
- **Experiment B, loop workload.** Execution time grows roughly linearly with the iterations. Lexing and parsing times stay nearly constant, because the loop body is parsed once and its tree is executed repeatedly.

## Experimental design

*Variables and controlled conditions.*

| | Experiment A | Experiment B |
| --- | --- | --- |
| Independent variable | 100, 1,000 or 10,000 assignments `x = x + 1;` | 1,000, 10,000 or 100,000 loop iterations |
| Kept constant | Variable name, statement form, one final `print` | Source text except for the digits of the limit |
| Measured | Time per stage, tokens, AST nodes, steps | Time per stage, tokens, AST nodes, steps |

All runs used one computer, one binary and the same compiler flags (GCC 13.3, `-O2`). The computer was a Linux virtual machine with two virtual cores of an Intel Xeon processor at 2.30 GHz.

### Why we measured this way

**Separate stages.** The [timing program](../../tools/bench.c) reads a monotonic clock around each stage. A single total would hide which stage grows. Reading the file, freeing the results and writing measurements stay outside the intervals.

**Repetition within one interval.** Lexing the small loop program takes about one microsecond. At this scale, the clock call itself and brief interruptions would weigh heavily. We repeat short stages and divide the interval by the number of repetitions. The shortest recorded interval was 0.19 ms.

**Ten runs in shuffled rounds.** Each run is a new process with an unrecorded warm-up. Every round visits all six conditions once in a new order, so a gradual change of the computer does not favor one size.

**Median and interquartile range (IQR).** An interruption can make a run much slower but not much faster, so we expected occasional high outliers. The median and the IQR are less sensitive to them than the mean and the standard deviation. We kept all 60 measurements, including the slow ones.

## Results

### Experiment A: more source code

![Median times for lexing, parsing and execution by number of assignments](../../experiments/results/experiment-a.png)

*Median time for one program. Both axes are logarithmic, and linear growth is parallel to the dotted line.*

| Assignments | Lexing (µs) | Parsing (µs) | Execution (µs) |
| ---: | ---: | ---: | ---: |
| 100 | 16.36 (0.53) | 12.77 (1.18) | 1.94 (0.05) |
| 1,000 | 168.35 (5.86) | 133.04 (8.66) | 20.56 (1.93) |
| 10,000 | 2,114.30 (132.60) | 1,165.33 (48.37) | 236.97 (36.53) |
| Growth, first step | 10.3× | 10.4× | 10.6× |
| Growth, second step | 12.6× | 8.8× | 11.5× |

*Medians of ten runs with the IQR in parentheses. Growth compares a median with the next smaller size.*

Every stage grows with the source, as each assignment adds six tokens, four nodes and one step. The hypothesis is supported, but with visible deviations in the second step. At 10,000 assignments, lexing and parsing together cost about 330 ns per assignment and execution about 24 ns. When every statement runs only once, preparing the program takes 14 to 15 times as long as running it.

### Experiment B: more iterations

![Median times for lexing, parsing and execution by number of loop iterations](../../experiments/results/experiment-b.png)

*Median time for one program. Lexing and parsing stay flat while execution follows the dotted line.*

| Iterations | Lexing (µs) | Parsing (µs) | Execution (µs) | Steps |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | 0.96 (0.03) | 0.60 (0.03) | 63.85 (0.70) | 3,005 |
| 10,000 | 0.97 (0.05) | 0.62 (0.07) | 634.04 (9.84) | 30,005 |
| 100,000 | 0.97 (0.05) | 0.59 (0.09) | 6,208.96 (77.95) | 300,005 |

*Medians of ten runs with the IQR in parentheses.*

Execution grew 9.9 and 9.8 times for ten times the iterations, and one step cost about 21 ns at every size. All three programs have 36 tokens and 20 AST nodes. The highest median is only 1.3% above the lowest for lexing and 4.7% for parsing. Both differences are smaller than the IQR of that stage at every size. Both hypotheses are supported.

### What the two experiments show together

A source statement is scanned and parsed once, so adding statements adds work to every stage. A loop iteration adds no tokens and no nodes. It only visits the existing tree again, at three steps per iteration.

The cost of preparing the loop program is about 1.6 µs, the time of 25 iterations. Beyond that point execution dominates, and at 100,000 iterations it accounts for more than 99.9% of the measured time. Improving the lexer or parser would therefore help long programs that run once, while programs with long loops would benefit almost only from faster execution.

## Deviations and variation

Exactly linear growth would give the same cost per token, node or step at every size. In Experiment A, the cost per token rose from 28.0 to 35.2 ns between 1,000 and 10,000 assignments, while the cost per node fell from 33.2 to 29.1 ns. The cost per step rose from 20.5 to 23.7 ns.

Our design offers one possible explanation. To keep the total work per interval equal, we processed the three programs 100, 10 and 1 times. Size and repetitions therefore changed together. After seeing the results, we ran a [supplementary check](../../experiments/supplementary/README.md) with 60 further measurements, which are kept apart from the final data.

*Supplementary check: median cost per unit over 15 runs.*

| Assignments | Repetitions | Lexing per token | Parsing per node | Execution per step |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | 1 | 30.7 ns | 28.6 ns | 19.4 ns |
| 1,000 | 10 | 27.7 ns | 37.2 ns | 20.8 ns |
| 10,000 | 1 | 36.3 ns | 29.8 ns | 26.5 ns |
| 10,000 | 10 | 34.2 ns | 39.2 ns | 30.7 ns |

With equal repetitions, the cost per node differs by only 4% and 5% between the sizes. This supports the explanation that the repetitions contributed to the low growth of parsing. A token still costs 18% and 24% more in the larger program, so the repetitions explain at most a part of the deviation in lexing. They do not explain the deviation in execution, where a step costs 37% and 48% more. The larger program uses more memory, which might matter for both, but we measured neither memory use nor cache behavior.

The spread differed between conditions. The two highest relative IQRs were 15.7% (parsing at 100,000 iterations) and 15.4% (execution at 10,000 assignments). In round 5, the program with 100 assignments was slow in all three stages, with execution 68% above its median. In the same round, execution at 100,000 iterations took 19% longer than its median. Other load on the computer is possible but was not recorded. We kept these runs. Without round 5, the medians of these two conditions would change by at most 3.4%.

## Limitations

**One virtual machine.** Its virtual cores may share a physical computer with other machines, whose load we could neither control nor observe. This can add variation, and the absolute times do not transfer to other computers. We expect the relation between the stages to be more stable, but we did not test it elsewhere.

**Repetitions and size are not separated in Experiment A.** The supplementary check was designed after seeing the results and covers two programs. It can support or weaken an explanation but does not prove a cause. The raw measurements of its first version were not saved, so we recorded it again and use only the recorded data.

**Few sizes and no fixed threshold.** Three sizes can show a trend close to linear but cannot exclude a small additional term. The plan also did not define how close to ten the growth must be, so "roughly linear" remains our judgment.

**Two simple programs.** They use at most two variables, declare none inside a block and contain only shallow expressions. The results do not show the cost of variable lookup in larger scopes or of deeply nested code.

**Descriptive statistics only.** We compare medians and IQRs and did not perform significance tests.

A follow-up study should use the same number of repetitions for all sizes, more sizes and a dedicated physical computer. Recording memory use and cache misses would allow the remaining deviations to be tested. Programs with many variables would show the cost of the linear lookup in our runtime.

## Reproducing the results

The [final data](../../experiments/results/README.md) contains all 60 raw measurements, the measured programs and the recorded environment. From the repository root, `make results OUT=experiments/results` recalculates the tables and charts. New measurements go to a separate folder:

~~~sh
make -B bench RUNS=10 OUT=build/recheck
make results OUT=build/recheck
~~~
