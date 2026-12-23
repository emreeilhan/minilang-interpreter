# Example programs

Build the interpreter with `make`, then run any program from the repository root:

~~~sh
./minilang examples/factorial.ml
~~~

Inputs are variables at the start of each program. Each `.out` file holds the exact
expected output. `make test` compares all of them.

| Program | Features |
| --- | --- |
| [arithmetic.ml](arithmetic.ml) | Precedence, parentheses, unary operators |
| [grades.ml](grades.ml) | Comparisons and nested conditionals |
| [factorial.ml](factorial.ml) | Variables, multiplication, while loop |
| [fibonacci.ml](fibonacci.ml) | Repeated assignment and loop execution |
| [average.ml](average.ml) | Sum and average, accumulation and division |
| [pattern.ml](pattern.ml) | Nested loops and output. `size` must be a whole number from 1 to 9. |
| [scope.ml](scope.ml) | Shadowing, outer assignment, local variables |
| [short_circuit.ml](short_circuit.ml) | Logical operators that avoid an invalid calculation |

## Programs that fail

These programs in [errors](errors) show one error category each. The `.err` file
holds the expected diagnostic, and the exit status is 1.

| Category | Command | Program output |
| --- | --- | --- |
| File | `./minilang examples/errors/no_such_file.ml` | None. The file does not exist. |
| Lexical | `./minilang examples/errors/lexical.ml` | None |
| Syntax | `./minilang examples/errors/syntax.ml` | None, although a valid `print` comes first |
| Runtime | `./minilang examples/errors/runtime.ml` | The output before the error |
| Resource limit | `./minilang --max-steps 1000 examples/errors/resource_limit.ml` | The output before the loop |
