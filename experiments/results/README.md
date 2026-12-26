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
| B: lexing and parsing times stay nearly constant | **Supported.** The highest median is 1% above the lowest for lexing and 5% for parsing. |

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

The source text changes only in the digits of the limit, so its size varies between 101 and
103 bytes. All three programs have 36 tokens and 20 AST nodes, so the work of the lexer and
the parser is nearly constant. The loop body is parsed once and its tree is executed again
in each iteration, at three steps per iteration. One step costs 21.2, 21.1 and 20.7 ns.

The differences of 1% and 5% in the table above compare the highest and the lowest of the
three medians: highest / lowest - 1. This gives 1.3% for lexing (970 and 958 ns) and 4.7%
for parsing (617 and 590 ns). Both differences are smaller than the IQR of every size.

## Unexpected results

- **Lexing grew 12.6 times from 1,000 to 10,000 assignments, more than linear.**
- **Parsing grew only 8.8 times in the same step, less than linear.**
- **Execution in experiment A grew 11.5 times in the same step.** For 10,000
  assignments, it also has the second-highest relative IQR of all, 15.4% of the median. We
  have no tested explanation for this.
- **Round 5 was slow for the smallest program.** For 100 assignments, lexing took 27%,
  parsing 38% and execution 68% longer than the median. For 100,000 iterations, execution
  in the same round took 19% longer. Other load on the computer is possible, but we did not
  measure it. These rows stay in the data and hardly affect the median.

![Every run relative to its median](variation.png)

The plan may have contributed to the first two results. It repeats scanning and parsing 100,
10 and 1 times for the three sizes of experiment A, so the size and the number of
repetitions change together. After recording the data, we timed two of the programs with 1
and 10 repetitions each. This [supplementary check](../supplementary/README.md) is not
part of the final data:

- **Parsing:** with equal repetitions, the cost per node of the two sizes differs by only 4%
  and 5%. This supports the explanation that the repetitions contributed to the low growth.
- **Lexing:** the larger program still costs 18% and 24% more per token with equal
  repetitions. The repetitions may explain a part of the deviation, but not all of it.
- **Execution:** the larger program also costs more per step with equal repetitions, so
  the repetitions do not explain its deviation.

The check supports these statements but does not prove a cause.

## Limits

- **The results describe one virtual machine**, one compiler and two program shapes. Other
  computers will give other times.
- **The virtual machine can add variability.** Its two virtual cores can share a physical
  computer with other machines, whose load we can neither control nor see. This may have
  caused slow runs such as round 5 and some of the larger IQRs, but we did not measure it.
- **The deviations from linear growth in experiment A are not fully explained.** Size and
  repetitions change together, and the remaining deviation of lexing and execution has no
  tested cause.
- Each interval includes one clock call, and execution includes the single `print`.
