# Architecture

Our C11 interpreter reads a MiniLang source file and builds an abstract syntax tree (AST) before executing any statement. The tree records the structure of the program. A separate [environment](../../src/environment.c) holds the values that change during execution.

## Why build the whole tree first?

Executing statements during parsing could let an early `print` produce output before the parser discovered a syntax error on the last line. We start execution only after the entire program parses successfully. Keeping the tree lets the [interpreter](../../src/interpreter.c) revisit a loop body without parsing it again. Execution, `--check` and `--ast` all use the same parser and grammar.

The trade-off is peak memory use. The source, tokens and growing tree coexist during parsing. The tree owns its copies of names and strings, so the driver can release the token array as soon as parsing ends.

## From source to execution

In this counter, the last pair of braces forms a standalone block. Each line ends with an LF byte.

~~~minilang
let i = 0;
while (i < 3) { i = i + 1; }
{ print(i); }
~~~

| Stage | Result for this program | How the driver uses the result |
| --- | --- | --- |
| Source reader | 54 bytes | Keeps the source for scanning and diagnostics. |
| Lexer | 27 tokens including EOF | Lists the tokens for `--tokens` or passes them to the parser. |
| Parser | 15 AST nodes | Stops silently for `--check`, prints the tree for `--ast` or starts execution. |
| Interpreter | 11 steps | The program prints `3` and exits with status 0. |

The comparison appears once in the tree. Each visit reads the current value of `i`. The first three checks see 0, 1 and 2. The fourth sees 3 and ends the loop.

## How a failure reaches the terminal

On failure, each stage returns `false` and fills a [Diagnostic](../../src/diagnostic.h) through a pointer supplied by the caller. The [driver](../../src/main.c) reports the error category and message on standard error. With source data and a valid position, it also [shows the line and a caret](../../src/diagnostic.c). If the file cannot be opened, the driver has only the path and the error to report.
