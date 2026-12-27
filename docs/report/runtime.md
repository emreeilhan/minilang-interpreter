# MiniLang runtime

## From syntax tree to program state

The runtime walks the complete syntax tree and revisits loop bodies as often as their conditions require. It keeps three pieces of state: the live variables, a step counter and the current nesting depth.

The following program declares `n` twice. Does the declaration inside the loop change the outer `n`, and why does it not fail in the second iteration?

~~~minilang
let n = 2;
let total = 0;
while (total < 20) {
    let n = n * 5;
    total = total + n;
}
print(n, total);
~~~

The program prints `2 20`. The outer `n` keeps its value. Each iteration creates a new local `n` with the value 10.

## Variables and block scope

### One array for all scopes

The project brief suggests a stack or a linked chain of scopes. Our [environment](../../src/environment.c) stores every live variable in a single dynamic array, ordered by declaration. A scope is the part of this array that begins at `scope_start`. Entering a block sets `scope_start` to the current count. Leaving it restores the previous count and start, which removes all local variables at once. The next iteration can therefore declare `n` again.

![Contents of the variable array before the loop, inside the first iteration and after its block](scope-stack.svg)

*The variable array during the first iteration. The dashed slot stays allocated for the next block.*

Lookup compares names from the newest entry down to the oldest, so it reaches the innermost declaration first. This rule covers both reads and assignments. In the example, `total = total + n;` finds the local `n` at index 2 and updates `total` at index 1 in the outer scope. The check for duplicate declarations uses the same search but stops at `scope_start`, which permits shadowing and still rejects a second `n` in one scope.

The interpreter evaluates an initializer before it adds the new name, so `n * 5` reads the outer `n`.

### Why we chose an array

*Alternatives for storing v live variables.*

| Structure | Block entry and exit | Lookup | Main drawback |
| --- | --- | --- | --- |
| Linked scopes | Allocate and free nodes | Up to v names | Many small allocations |
| Hash table per scope | Create and free a table | Few names per scope | More code and memory |
| Shared array | Update two indices | Up to v names | Growth can move entries |

We chose the array because entering a block needs no allocation. A loop that declares a local variable reuses the same slot in every iteration.

The price is linear lookup. With 200 variables, reading the oldest one takes 200 name comparisons. The programs in our [experiments](../../experiments/workloads.py) hold at most two variables, so the measurements do not show this cost. Growth can also move the array and invalidate pointers to its entries, so the interpreter never keeps such a pointer across a declaration.

Entries borrow their names from the syntax tree. This avoids a copy per declaration but requires the tree to outlive execution, which the [driver](../../src/main.c) guarantees.

## Execution

### Statements and expressions

The [interpreter](../../src/interpreter.c) uses one recursive function for statements and one for expressions. Each selects its action with a `switch` on the node kind. We preferred this to function pointers inside the nodes because the tree remains plain data, and the compiler warns when a `switch` misses a node kind.

Every function returns whether it succeeded. The first failure fills a shared diagnostic, and each caller returns at once. C offers `longjmp` as a shorter way out of deep recursion, but it would skip the code that leaves blocks and frees buffers. With ordinary returns, success and failure use the same cleanup path.

### Conditional evaluation

An `if` evaluates its condition once and executes only the selected block. The interpreter never visits the other branch, so `if (0) { print(1 / 0); }` succeeds: a runtime error reports an operation that was carried out, and this division was not. Syntax errors are found in both branches, because parsing comes first.

Likewise, `&&` and `||` evaluate the right operand only if it can still change the result. All other binary operators evaluate both sides first.

*Results of four logical expressions.*

| Expression | Right operand | Result |
| --- | --- | --- |
| `0 && 1 / 0` | Skipped | 0 |
| `2 \|\| missing` | Skipped | 1 |
| `5 && 7` | Evaluated | 1 |
| `5 && 1 / 0` | Evaluated | Division by zero at the `/` |

The first two rows succeed because the invalid operand is never evaluated. The third row shows that a logical result is always 0 or 1, never the operand itself.

### Numbers and output

Division by zero, including negative zero, is an error. Every arithmetic result that is not finite (infinite or not a number) is also rejected at once, so the diagnostic points to the operator that caused it.

`print` evaluates all expressions before it writes anything. For example, `print("Result:", 1 / 0);` leaves no partial line. The cost is one temporary buffer for each `print` that contains an expression.

Whole numbers with an absolute value below 10²¹ appear in full, and other values use up to 15 significant digits. The sum 0.1 + 0.2 therefore appears as 0.3, although comparing it with 0.3 yields 0. Printing 17 digits would expose this difference but clutter ordinary results.

## Limits on execution

### Counting steps

We charge one step when a statement begins and one for each evaluation of a loop condition. The second rule stops `while (1) {}`, whose body contains no statement to count. A standalone block is itself a statement and costs one step in addition to its contents. The braces of an `if` or `while` body cost no extra step.

*Steps used by the example program.*

| Source of steps | Count |
| --- | ---: |
| Two declarations, the `while` statement and the final `print` | 4 |
| Conditions: two true, one false | 3 |
| Two statements in each of two iterations | 4 |
| **Total** | **11** |

With `--max-steps 11` the program finishes. With 10 it stops at the `print` on line 7. We chose a step count over a time limit because it stops at the same point on every computer and can be tested exactly. A step is not a unit of time, however, since a long expression costs no extra steps. The default of 10,000,000 steps would take roughly 0.2 seconds at the rate measured in [Experiment B](../../experiments/results/README.md).

### Bounding recursion

Walking a tree recursively uses the C stack. The runtime counts active blocks and expression nodes together and stops above 1,000 levels. The parser already limits blocks and expressions to 128 levels each, so a program read from a file reaches at most 257 levels: 128 blocks, 128 operators and one leaf. The runtime limit protects against trees from other sources, such as our tests.

## Verification and limitations

### Testing without the parser

The [runtime tests](../../tests/runtime.py) describe trees in a small prefix notation, for example `(print (+ 2 3))`. A parser defect therefore cannot hide a runtime defect, and the trees can be deeper than the parser allows.

At revision [f0f5684](https://github.com/emreeilhan/minilang-interpreter/commit/f0f5684d5a6c8aac8af31bd2aea04dd296b63e1a), all 78 cases passed on Linux x86-64 with GCC 13.3 and Clang 18, and again with GCC using AddressSanitizer and UndefinedBehaviorSanitizer.

LIM-009 declares 200 variables and prints a sum, which causes six allocations: five for the growing array and one for the print buffer. The test makes each one fail in turn. Every failure produced a resource-limit error and left no allocation behind.

### Limitations and possible improvements

Lookup is linear, and a loop searches for the same names in every iteration. A pass before execution could replace names with array positions. It would still have to report undeclared names at runtime, because MiniLang permits them in code that is never executed.

Tree walking also has a cost of its own: every expression node needs function calls and a depth check. Bytecode might reduce this but would add a compilation stage, which seemed excessive for a small language.
