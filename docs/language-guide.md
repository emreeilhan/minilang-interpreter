# MiniLang language guide

MiniLang runs a source file from top to bottom. Variables hold numbers, blocks
control which names are visible, and `print` writes to standard output.

## Run a first program

From the repository root, build with a C11 compiler and Make. Create a
directory for practice files that Git ignores.

~~~sh
make
mkdir -p build
~~~

Save this program as `build/sum.ml`. It adds the numbers 1 to 3.

~~~minilang
let i = 1;
let total = 0;

while (i <= 3) {
    total = total + i;
    i = i + 1;
}

print("Sum:", total);
~~~

Inspect the program, check its syntax and run it.

~~~sh
./minilang --tokens build/sum.ml
./minilang --ast build/sum.ml
./minilang --check build/sum.ml
./minilang build/sum.ml
~~~

Follow the loop condition `i <= 3` through the four commands.

1. `--tokens` shows `<=` as a single `LESS_EQUAL` token.
2. `--ast` shows one `Binary LESS_EQUAL` node under `While` in the abstract
   syntax tree (AST). Its children are `Variable i` and `Number 3`.
3. `--check` parses the whole file without running it. Success is silent.
4. During execution, the interpreter evaluates that same node four times.
   For `i` equal to 1, 2 and 3, the condition is true and the running total
   grows from 1 to 3 to 6. At 4 the condition is false, so the loop ends
   and the program prints one line.

~~~text
Sum: 6
~~~

The test comes before the body. If `i` starts at 4, the loop runs zero
times and the program prints `Sum: 0`.

To run the [factorial example](../examples/factorial.ml) without creating a file,
use `./minilang examples/factorial.ml`. The [examples directory](../examples/README.md)
pairs each program with its expected output.

## Names, numbers and comments

- Names start with an ASCII letter or `_`. The remaining characters can also
  include digits. `score`, `Score` and `_score2` are three different names.
- The five reserved words are `let`, `if`, `else`, `while` and `print`.
- Write numbers as digits, optionally followed by a decimal point and more
  digits. Use `0.5` and `5.0`. The forms `.5`, `5.` and `1e3` are invalid.
  In `-5`, the minus sign is a unary operator.
- Spaces, tabs and line breaks separate tokens. A newline cannot replace a
  semicolon. Outside a string, `//` starts a comment that ends at the line break.

## Statements and scope

| Statement | Example | Effect |
| --- | --- | --- |
| Declaration | `let n = 3;` | Create a variable with an initial value in the current scope. |
| Assignment | `n = n - 1;` | Update the nearest visible declaration of `n`. |
| Output | `print("Left:", n);` | Write one or more comma-separated items. |
| Block | `{ let x = 1; }` | Create a local scope that ends at the closing brace. |
| Conditional | `if (n) { print(n); } else { print("Done"); }` | Run only the selected block. The `else` block is optional. |
| Loop | `while (n > 0) { n = n - 1; }` | Repeat the block while the condition is true. |

End declarations, assignments and `print` statements with `;`. Leave the
semicolon off after a closing brace. Declarations require an initializer.
Assignment is a statement, so `a = b = 5;` and `if (a = 5) {}` are invalid.
Use `==` for comparison.

Conditions require parentheses and bodies require braces, even for a single
statement. To test another condition, nest an `if` inside the `else` block as in
[grades.ml](../examples/grades.ml). Empty blocks and empty programs are valid.

Use `while` for all loops. The language has no `for`, `break` or `continue`
statements. See [Fibonacci](../examples/fibonacci.ml) for updating several
variables and [the pattern example](../examples/pattern.ml) for nested loops.

### Shadowing and assignment

The program starts in global scope. Lookup begins in the innermost block and
works outward. A local declaration can hide an outer variable with the same
name. The initializer runs **before** the local name becomes visible.

~~~minilang
let x = 10;
let total = 0;
{
    let x = x + 1;  // Read the outer x and create a local x.
    total = x;      // Update the outer total.
    print(x, total);
}
print(x, total);
~~~

~~~text
11 11
10 11
~~~

Leaving the block removes the local `x`. The assignment to `total` survives.
Each loop iteration gets a fresh scope, so a local variable can be declared
again on the next iteration. See [scope.ml](../examples/scope.ml).

Reading or assigning an undeclared name and declaring a name twice in the
same scope are runtime errors. They occur only if execution reaches that code.

### Why a loop counter can get stuck

Copy `build/sum.ml` to `build/shadow.ml`. In the copy, change only the
assignment `i = i + 1;` to the declaration `let i = i + 1;`.

~~~sh
./minilang --check build/shadow.ml
./minilang --max-steps 14 build/shadow.ml
~~~

The syntax check passes. Each iteration reads the outer `i` (1), creates
a local `i` (2) and discards it at the closing brace. The next test still
sees 1, so the program hits the step limit before reaching `print`.
Removing `let` makes the assignment update the outer counter again.

## Expressions and operators

MiniLang uses C's `double` for all numbers and has no separate Boolean type.
Zero is false and every nonzero number, including a negative number, is true.
The names `true` and `false` are ordinary identifiers. For example,
`let true = 12;` declares a variable whose value is 12.

Comparisons and logical operators always produce `0` or `1`.

~~~minilang
print(!!-1, !0, 2 && 7, 0 || 4);
~~~

~~~text
1 1 1 1
~~~

### Precedence and associativity

Operators appear below from highest to lowest precedence. Associativity
determines how operators at the same level group.

| Operators | Meaning | Associativity |
| --- | --- | --- |
| `( )` | Explicit grouping | Innermost first |
| `+` `-` `!` | Unary identity, negation, logical NOT | Right to left |
| `*` `/` | Multiplication, floating-point division | Left to right |
| `+` `-` | Addition, subtraction | Left to right |
| `<` `<=` `>` `>=` | Order comparisons | Left to right |
| `==` `!=` | Equality, inequality | Left to right |
| `&&` | Logical AND | Left to right |
| `\|\|` | Logical OR | Left to right |

~~~minilang
print(2 + 3 * 4, (2 + 3) * 4);
print(20 - 5 - 3, 20 - (5 - 3));
let x = 12;
print(0 < x < 10, 0 < x && x < 10);
~~~

~~~text
14 20
12 18
1 0
~~~

The last line shows why a range needs two comparisons joined by `&&`.
MiniLang groups `0 < x < 10` as `(0 < x) < 10`. With `x = 12`, the first
comparison gives `1`, so the second comparison becomes `1 < 10`.
See [arithmetic.ml](../examples/arithmetic.ml) for more grouping examples.

### Short-circuit evaluation

`a && b` skips `b` when `a` is false. `a || b` skips `b` when `a` is true.
Both expressions below skip the division.

~~~minilang
let count = 0;
let total = 12;
if (count != 0 && total / count >= 5) {
    print("Average is at least five");
} else {
    print("No qualifying average");
}
print(count == 0 || total / count < 5);
~~~

~~~text
No qualifying average
1
~~~

The skipped operand must still have valid syntax. To see the same guard
with a nonzero divisor, run [short_circuit.ml](../examples/short_circuit.ml).

## Strings, output and rounding

A `print` item can be a numeric expression or a double-quoted string literal.
Strings can appear only as direct items in `print`. They cannot be stored in
variables or joined with `+`. Inside a string, `//` is ordinary text. Use
`\n` for a newline, `\t` for a tab, `\"` for a quote and `\\` for a backslash.
Other escapes and literal line breaks inside strings are invalid.

`print` separates items with one space and adds a final newline. It evaluates
all items before writing any of them. If one expression fails, that statement
produces no output.

~~~minilang
print("She said \"hello\" //", 7 / 2);
print(0.1 + 0.2, 0.3, 0.1 + 0.2 == 0.3);
~~~

~~~text
She said "hello" // 3.5
0.3 0.3 0
~~~

Most decimal fractions have no exact binary representation. Here the stored
sum differs slightly from the stored value of `0.3`. Equality compares those
stored values directly, even though rounding makes them look identical.

Both signs of zero print as `0`. Whole numbers with magnitude below 10²¹
print in full without a decimal point. Other values use up to 15 significant
digits and may appear in scientific notation. To write such a value in source
code, use decimal digits or an arithmetic expression.
In [average.ml](../examples/average.ml), a loop sums ten squares and a single
division after the loop gives their average.

## Errors and limits

The interpreter scans and parses the entire file before execution. A lexical
or syntax error anywhere prevents all program output. Diagnostics go to
stderr. The exit status is 0 on success and 1 on error.

### What does `--check` catch?

| Error category | Example | Result of `--check` |
| --- | --- | --- |
| File | [Missing source file](../examples/errors/no_such_file.err) | Fails when opening the file. |
| Lexical | [Unexpected `@`](../examples/errors/lexical.ml) | Fails while scanning tokens. |
| Syntax | [Missing semicolon](../examples/errors/syntax.ml) | Fails while parsing. |
| Runtime | [Division by zero](../examples/errors/runtime.ml) | Passes. Division happens during execution. |
| Resource limit | [Loop that never ends](../examples/errors/resource_limit.ml) | Passes. Only execution consumes steps. |

Source size and nesting limits apply during `--check` because the interpreter
still reads and parses the file. See [the error examples](../examples/README.md#programs-that-fail)
for commands to reproduce all five cases.

Try `./minilang --check examples/errors/runtime.ml` and then
`./minilang examples/errors/runtime.ml`. The first command succeeds silently.
The second prints `Total cost: 120` before division by zero stops execution.
Output from earlier statements remains visible.

### Default limits

| Limit | Default behavior |
| --- | --- |
| Source size | Up to 1 MiB (1,048,576 bytes), including comments and whitespace. |
| Numbers | A literal that overflows or underflows to zero fails during scanning. Division by zero and non-finite arithmetic results fail at runtime. |
| Expressions | Up to 128 levels on any path. A number or name has depth zero. Each unary operator, binary operator or grouping pair adds one. The parentheses required by `print`, `if` and `while` add none. |
| Blocks | Up to 128 nested blocks, independent of expression depth. Consecutive blocks do not add depth. |
| Execution | Up to 10,000,000 steps. Use `--max-steps N` with a positive integer to change the budget. |

Each statement costs one step, including a standalone block. Each `while`
condition test costs an additional step, including the final false test.
The braces around an `if` or `while` body cost no extra step. The first
program uses **14 steps** (two declarations, one loop statement, four tests,
six assignments and one print). Try `./minilang --max-steps 13 build/sum.ml`
to stop just before the print.

The runtime also guards against more than 1,000 active blocks and expression
nodes combined. The [parser's nesting limits](module-contracts.md#limits)
keep programs read from a file below that guard.

For more ways to inspect a program, see the [command-line options](../README.md#command-line)
and the [AST example](../README.md#reading-the-ast).
