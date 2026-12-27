# Conclusion and limitations

The counter program shows why the distinction between program structure and execution matters. Its comparison appears once in the tree and runs four times. Its final block adds one node and one execution step. Removing just the braces preserves the value printed on success but changes whether the program finishes within ten steps.

## How the design affects testing and performance

Keeping parsing separate from execution gives us a way to locate faults. If an expression produces the wrong value, we can inspect its grouping with `--ast` and use the [runtime probe](../../tests/runtime.c) to evaluate a known tree. Running the source through the CLI then checks whether the two stages agree. This last check connects an internal decision, such as retaining a block node, to a result a user can observe.

In [Experiment A](../../experiments/results/summary.md), moving from 1,000 to 10,000 assignments multiplied lexing time by 12.6 and parsing time by 8.8. The supplementary check suggests that the changing repetition count contributed to the parsing result. It leaves the rise in execution cost per step unexplained.

## Three design limits

**Allocation.** The [AST allocator](../../src/ast.c) tracks nodes and text copies individually. This makes cleanup reliable even after a syntax error, at the cost of a header and an allocation per object. An arena could serve many objects from one block. It would still need to align each object and could leave unused space in the last block.

**Nesting.** The [parser](../../src/parser.c) bounds nesting to protect the C stack. Even a long sum can reach the limit. An iterative traversal with an explicit stack could handle deeper trees. This would shift storage to the heap and require a memory limit. The parser and tree printer would also need to support the extra depth.

**Variable lookup.** The [environment](../../src/environment.c) searches backward through active names. Both experiments use at most two variables. Before adding a hash table, we would time reads of the oldest and newest bindings in larger scopes while holding the loop count fixed.

## What the evidence shows

All 281 automated tests passed. The error cases show why we parse the entire file before execution. A syntax error on the last line prevents even the first `print`. Once parsing succeeds, the interpreter can reuse the tree. In Experiment B, increasing the loop from 1,000 to 100,000 iterations left median parsing time between 0.590 and 0.617 µs while execution time rose from 63.85 to 6,208.96 µs. Every iteration reused the same 20-node tree.
