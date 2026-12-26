# Findings

These are the final measurements for the plan in [experiments/README.md](../README.md):
six conditions, 10 runs each, 60 measurements in total. They were recorded in one session
from a clean checkout of `main` at `6213c60`. No measurement was repeated or removed.
The computer is a Linux virtual machine with two virtual cores. Details are in
[environment.json](environment.json), and all medians and IQRs are in
[summary.md](summary.md).

| Hypothesis | Result |
| --- | --- |
| A: the time of every stage grows roughly linearly with the number of assignments | **Supported, with deviations.** Ten times the assignments took 8.8 to 12.6 times as long. |
| B: execution time grows roughly linearly with the iterations | **Supported.** Ten times the iterations took 9.9 and 9.8 times as long. |
| B: lexing and parsing times stay nearly constant | **Supported.** The medians differ by 1% for lexing and 5% for parsing, less than the IQR of single conditions. |

## Experiment A: more source code

![Median times for experiment A](experiment-a.png)

Every added assignment gives the lexer six more tokens, the parser four more nodes and the
interpreter one more step, so all three stages have more work. If the growth were exactly
linear, the cost of one token, node or step would be the same in every row:

| Assignments | Lexing per token | Parsing per node | Execution per step |
| ---: | ---: | ---: | ---: |
| 100 | 26.8 ns | 31.5 ns | 19.0 ns |
| 1,000 | 28.0 ns | 33.2 ns | 20.5 ns |
| 10,000 | 35.2 ns | 29.1 ns | 23.7 ns |

## Experiment B: more iterations

![Median times for experiment B](experiment-b.png)

The source text changes only in the digits of the limit, so the lexer and the parser do the
same work for every size. The loop body is parsed once and its tree is executed again in
each iteration, at three steps per iteration. One step costs 21.2, 21.1 and 20.7 ns.
Only execution has more work.

## Unexpected results

- **Lexing grew 12.6 times from 1,000 to 10,000 assignments, more than linear.**
- **Parsing grew only 8.8 times in the same step, less than linear.**
- **Execution in experiment A grew 11.5 times in the same step.** Its IQR for 10,000
  assignments is also the second largest of all, 15.4% of the median. We have no tested
  explanation for this.
- **Round 5 was slow for the smallest program.** For 100 assignments, lexing took 27%,
  parsing 38% and execution 68% longer than the median. For 100,000 iterations, execution
  in the same round took 19% longer. Another process may have used the computer. These
  rows stay in the data and hardly affect the median.

![Every run relative to its median](variation.png)

The first two results are partly caused by our own plan. It repeats scanning and parsing
100, 10 and 1 times for the three sizes of experiment A, so the size and the number of
repetitions change together. After recording the data, we timed the same programs with
other repetitions, 15 runs each. This check is not part of the final data:

| Program | Repetitions | Lexing per token | Parsing per node |
| --- | ---: | ---: | ---: |
| 1,000 assignments | 1 | 31.3 ns | 27.3 ns |
| 1,000 assignments | 10 (plan) | 27.3 ns | 32.7 ns |
| 10,000 assignments | 1 (plan) | 35.5 ns | 28.1 ns |
| 10,000 assignments | 10 | 32.9 ns | 37.6 ns |

With one repetition for both sizes, the cost per node is almost equal, so parsing grows
about linearly. Lexing still costs more per token for the larger program, but the
difference shrinks from 30% to 13%. The remaining difference is not explained by this check.

To repeat one line, run `build/bench experiments/results/programs/A-1000.ml 1 1`. The
third and fourth values are the lexing and parsing times in nanoseconds.

## Limits

- The results describe one virtual machine, one compiler and two program shapes. Other
  computers will give other times.
- In experiment A, size and repetitions change together, as described above.
- Each interval includes one clock call, and execution includes the single `print`.
