# Supplementary repetition check

In the [final data](../results/README.md), lexing and parsing did not grow exactly
linearly from 1,000 to 10,000 assignments. Experiment A repeats scanning and parsing 10
times for the first size and once for the second, so size and repetitions change
together. This check times both sizes with both numbers of repetitions.

It was made after the final data and because of it. It is not part of the final data and
does not change the hypotheses or the results.

## Recorded check

There are four conditions with 15 runs each, 60 measurements in total. They were
recorded once, on a virtual machine with the same recorded details as for the final data
(see [environment.json](data/environment.json)). Every row is in [raw.csv](data/raw.csv).

- [repeat_check.py](repeat_check.py) uses the measured programs `A-1000.ml` and
  `A-10000.ml` from the final data and the same timing program, `build/bench`.
- The repetitions of execution change together with those of scanning and parsing.
- Every round visits the four conditions once in a shuffled order with a fixed seed.
- Cost per unit = interval / repetitions / tokens, AST nodes or steps. The table shows the
  median of the 15 runs and the IQR, computed as in the main experiment.

| Assignments | Repetitions | Lexing per token | Parsing per node | Execution per step |
| ---: | ---: | ---: | ---: | ---: |
| 1,000 | 1 | 30.7 ns (IQR 4.2) | 28.6 ns (IQR 3.0) | 19.4 ns (IQR 2.1) |
| 1,000 | 10 | 27.7 ns (IQR 2.0) | 37.2 ns (IQR 6.3) | 20.8 ns (IQR 5.0) |
| 10,000 | 1 | 36.3 ns (IQR 6.7) | 29.8 ns (IQR 1.1) | 26.5 ns (IQR 5.0) |
| 10,000 | 10 | 34.2 ns (IQR 3.7) | 39.2 ns (IQR 1.7) | 30.7 ns (IQR 4.3) |

What the data shows:

- **Parsing:** with equal repetitions, the medians of the two sizes differ by 4% and 5%.
  For the same program, a node costs 30% and 32% more with 10 repetitions than with one.
  This supports the explanation that the repetitions contributed to the low growth of
  parsing in the final data.
- **Lexing:** a token of the larger program costs 18% and 24% more with equal
  repetitions, and 31% more with the repetitions of the plan. The repetitions may explain
  a part of the difference, but not all of it.
- **Execution:** a step of the larger program costs 37% and 48% more with equal
  repetitions. The repetitions do not explain this deviation.

The check shows how the times change with the repetitions, but not why. We did not measure
memory use or caches. It covers two programs on one shared virtual machine, and the IQRs
reach 24% of the median.

## Repeat it

Run these commands from the repository root. The folder must not exist yet, so the
recorded data cannot be replaced.

~~~sh
make -B minilang build/bench
python3 -B experiments/supplementary/repeat_check.py record build/repeat-check
python3 -B experiments/supplementary/repeat_check.py summarize build/repeat-check
~~~

To compute the table above from the recorded data, without measuring:

~~~sh
python3 -B experiments/supplementary/repeat_check.py summarize experiments/supplementary/data
~~~

## Earlier check without raw data

The first version of this check ran shortly after the final data. **Its raw measurements
were not saved and are not available.** Only the printed medians remain, so nobody can
check them. We therefore recorded the check again and base our statements on the recorded
data only.

The first version ran `build/bench PROGRAM REPETITIONS REPETITIONS` 15 times in a row for
each of eight conditions, without shuffling, 120 runs in total. These are all its medians:

| Assignments | Repetitions | Lexing per token | Parsing per node | Execution per step |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 1 | 30.6 ns | 29.3 ns | 30.7 ns |
| 100 | 100 | 26.8 ns | 29.1 ns | 19.1 ns |
| 1,000 | 1 | 31.3 ns | 27.3 ns | 18.8 ns |
| 1,000 | 10 | 27.3 ns | 32.7 ns | 20.1 ns |
| 1,000 | 100 | 29.7 ns | 37.9 ns | 20.2 ns |
| 10,000 | 1 | 35.5 ns | 28.1 ns | 23.6 ns |
| 10,000 | 10 | 32.9 ns | 37.6 ns | 30.3 ns |
| 10,000 | 50 | 30.6 ns | 37.8 ns | 25.0 ns |
