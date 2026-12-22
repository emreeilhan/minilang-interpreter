# MiniLang module contracts

Emre owns the source reader, lexer, parser, and AST. Ufuk owns the CLI and runtime. The parser hands the runtime a complete program AST. The runtime can also use hand-built ASTs for isolated tests.

## Build

MiniLang targets C11. Run `make` from the repository root to build the interpreter.

## Source positions

The source reader provides an immutable byte buffer and its length. A `SourceSpan` stores a zero-based byte offset and length, plus the one-based line and byte column of the start. Its byte range is half-open. A tab advances one column. LF, CR and CRLF each advance one line and reset the column to one. CRLF occupies two bytes. EOF has zero length at the end of the buffer.

## Tokens

Every token has a kind and a source span. The lexer emits tokens in source order and ends the list with one EOF token, including for empty source.

| Kind | Spelling or payload |
| --- | --- |
| `LET`, `IF`, `ELSE`, `WHILE`, `PRINT` | The five case-sensitive keywords |
| `IDENTIFIER` | A borrowed source slice starting with an ASCII letter or underscore and continuing with ASCII letters, digits, or underscores |
| `NUMBER` | A finite `double` parsed from digits with an optional decimal point and digits. A leading sign is a separate token. |
| `STRING` | Owned decoded bytes and their length. The lexer removes the quotes and decodes `\n`, `\t`, `\"`, and `\\`. |
| `LPAREN`, `RPAREN`, `LBRACE`, `RBRACE`, `COMMA`, `SEMICOLON` | `(` `)` `{` `}` `,` `;` |
| `PLUS`, `MINUS`, `STAR`, `SLASH` | `+` `-` `*` `/` |
| `ASSIGN`, `EQUAL`, `NOT_EQUAL`, `LESS`, `LESS_EQUAL`, `GREATER`, `GREATER_EQUAL` | `=` `==` `!=` `<` `<=` `>` `>=` |
| `AND`, `OR`, `NOT` | `&&` `\|\|` `!` |
| `EOF` | No payload |

The lexer consumes the longest valid operator and skips whitespace and `//` comments outside strings. Unknown string escapes, raw line breaks inside strings, embedded NUL bytes, and unterminated strings are lexical errors. The decimal point is always `.`.

## Parser interface

Call `parse(&source, &tokens, &ast, &error)` after lexing. Pass a fresh output
slot. On failure the parser releases the partial tree and returns false with
one diagnostic. On success the caller owns the AST and may free the tokens.
Keep the source for diagnostic excerpts. A successful syntax check can free
the tree immediately. Only a complete tree may be passed to the runtime.

Statement spans include their final semicolon or closing brace. Grouping
widens the expression span to include parentheses without adding an AST
node. Operator and identifier spans retain their exact token positions.

### Token consumption

`statement` consumes the leading keyword of a declaration, print, if or while.
For both `let x = 1;` and `x = 1;`, `binding` begins at the name and consumes
the semicolon. The print helper consumes its parentheses, items and semicolon.
The control-flow helper owns the condition delimiters and optional else.
Every call to `block` begins at the opening brace and consumes both braces.

### Precedence climbing and nesting limits

The loop accepts a binary operator when its priority reaches `minimum`.
The right operand starts with a minimum one higher than that priority.
For `2 + 3 * 4`, multiplication (6) meets the right-hand minimum (6)
after addition (5), so the parser builds `2 + (3 * 4)`. For `20 - 5 - 3`,
the second minus (5) falls below 6. The outer loop consumes it after
building `20 - 5`. Prefix operators take another prefix or primary as their
operand. Parentheses restart the priority search at the lowest level.

Each expression begins with a `budget` of 128. A group, prefix operator or
binary operator reserves one level before descending. The returned `height`
counts the deepest path already built. A leaf has height zero, a group or
prefix adds one, and a binary node uses `1 + max(left, right)`. Grouping
counts even though the parser stores no extra AST node for parentheses.

For example, `1 + -x` has height two. Extending it to `1 + -x + 2` raises
the height to three. Checking the left height before each iteration protects
against long chains that grow the tree without increasing recursion depth.
The block counter is separate. Both branches of an if start at the same
enclosing depth. See the [limits and boundaries](../README.md#parsing).

## Abstract syntax tree

The program root contains an ordered statement list executed in global scope. Every expression, statement, and print item carries a span. Unary and binary expressions keep the operator span for runtime diagnostics. Declarations and assignments also keep the span of the name.

| Expression | Fields |
| --- | --- |
| Number | `double` value |
| Variable | Identifier |
| Unary | Operator kind and operand |
| Binary | Operator kind, left operand, right operand |

| Statement | Fields |
| --- | --- |
| Declaration | Identifier and initializer |
| Assignment | Identifier and value expression |
| Print | One or more items in source order. Each item is an expression or decoded string. |
| If | Condition, then block, and optional else block |
| While | Condition and body block |
| Block | Ordered statement list |

The parser produces a complete AST before execution. `--check` ends after parsing, and `--ast` displays the AST. Both modes return without executing it. Strings appear as direct print items. Assignment is a statement.

Each block execution creates a fresh scope, including each iteration of a loop body. Evaluate a declaration’s initializer before binding its name. Lookup and assignment search from innermost scope outward. `&&` and `||` evaluate their right operand only when needed. For the step limit, count each statement on entry and each while condition evaluation, including the final false check. A standalone block counts as a statement. For an `if` or `while` body, count each contained statement as it begins.

## Diagnostics

The caller supplies a single diagnostic slot. A module reports failure with the first diagnostic, which contains a category, optional source span, and a short message in a fixed 256-byte buffer including the terminator. The CLI renders the diagnostic once to `stderr`, leaving `stdout` for normal output. CLI modes exit with `0` on success and `1` on failure.

| Category label | Typical failure |
| --- | --- |
| File error | File missing or unreadable |
| Lexical error | Invalid character, numeric literal, or string |
| Syntax error | Missing semicolon or unexpected token |
| Runtime error | Division by zero, duplicate declaration, or undeclared name |
| Resource-limit error | Source size, nesting, execution-step limit, or allocation failure |

With a source span, use `path:line:column: Category: message`. For a file-level failure, use `path: Category: message`.

```text
program.ml:4:13: Runtime error: division by zero.
program.ml: File error: could not open file.
```

## Memory ownership

| Owner | Keeps alive or frees |
| --- | --- |
| Source reader result | Owns source bytes. The CLI keeps them alive through diagnostics. |
| Token list | Owns token storage and decoded string buffers. Token lexeme slices borrow source bytes. |
| AST | Owns all nodes, lists, NUL-terminated identifier copies, and decoded print string copies with their byte lengths. Positions are stored by value. The CLI can free tokens as soon as parsing succeeds. |
| Runtime | Owns scopes and bindings. Bindings borrow names from the AST and store numeric values by value. Destroy runtime scopes before freeing the AST. |

Each builder cleans up partial output on failure and transfers ownership of a complete result to its caller on success. The CLI releases results it received, including when a later stage fails.

## First integration checks

- Parse `print(2 + 3 * 4);` into a print item containing addition with multiplication as its right operand. Execute an equivalent hand-built AST and expect `14`.
- Execute `let x = 1; { let x = x + 1; print(x); } print(x);` and expect `2`, then `1` on separate lines.
- Execute `print(0 && (1 / 0));` and expect `0`. Run `while (1) {}` with a small step budget and expect a resource-limit error.
- Parse `print(1); let x = ;` and expect a syntax error and empty program output.

### Building and releasing an AST

Start with `Ast ast = {0}`. The parser allocates expressions, statements and
print items with the helpers in [ast.h](../src/ast.h). Set the union member
matching the node kind. Use `ast_copy` for identifier slices and decoded string
bytes. Record the decoded length separately from the quoted source span.

Append fresh statements to `ast.program` or a block with `ast_append_stmt`.
Append print items with `ast_append_item`. Each list owns its ordering links.
The runtime iterates from `first` through `next`. Branch and loop bodies point
to STMT_BLOCK nodes. A missing else is NULL, an empty else is a real block.

Check every allocation result. On NULL, propagate the diagnostic and call
`ast_free(&ast)` before returning failure. On success the caller owns the tree.
Do not copy the owning Ast by value or free individual pointers. Each allocation
is tracked independently of tree edges, so cleanup also covers detached nodes
and uses constant call-stack space. Destroy runtime bindings before the AST.

For experiments, use `ast.node_count`. It counts each expression, statement
(including blocks) and print item once. It excludes the program wrapper and
text copies. The number of lines in `--ast` can differ because the display
includes a `Program` heading and shows each expression directly under `Print`.
For example, `print("x", 1, 2);` has six nodes (one statement, three print
items and two number expressions) and five display lines.

### AST allocation layout

Each allocation uses one malloc call for a header followed by a payload.
The header links to the previous allocation. Its max_align_t alignment makes
the payload suitable for the AST types, including pointers and doubles.
In C, adding one to a header pointer skips sizeof *entry bytes including
padding. The builder receives the payload address. Only ast_free passes
the original header address to free, saving the next link first.

This costs one padded header per allocation. In return, teardown visits
each allocation once without following expression or statement pointers.
The deep cleanup test stresses this property only. It does not define the
nesting depth accepted by the language.

## Runtime

`interpret` in [interpreter.h](../src/interpreter.h) executes a complete AST. It
writes program output to the given stream, reports the number of charged steps and
returns false with the first diagnostic. It frees all runtime storage before it
returns. The caller still owns the AST.

### AST display interface

The CLI calls `ast_print` from [ast.h](../src/ast.h) for `--ast`. It writes the
indented tree to the given stream and does not change the tree. It reads only
the completed AST, so the caller may release the tokens and source first.

The display starts with `Program` and visits children in source order, using
two spaces per level. Operator names match `--tokens`. The display starts
with `DBL_DIG` significant digits and increases precision up to
`DBL_DECIMAL_DIG` when the shorter text would parse as a different `double`.
This keeps `0.1` short and preserves the difference between `1` and
`1.0000000000000002`.

Decoded strings appear in quotes. Newlines, tabs, quotes and backslashes
use MiniLang escapes. Other ASCII control bytes appear as `\xHH` in the
display. Each item stays on one line.

### Scopes

All live variables share one dynamic array. A scope is the part of the array that
starts at `scope_start`. Entering a block saves the old start and moves it to the
current end. Leaving a block lowers the count, so it needs no allocation or
search. Lookup scans backward from the newest variable, which visits the innermost
scope first. Duplicate checks stop at `scope_start`.

The array is simple and makes each loop iteration cheap. Its limitation is that
lookup time grows with the number of live variables. A hash table would be faster
for programs with many variables but needs more work on each scope exit.

### Runtime number output

Zero, including negative zero, prints as `0`. Whole numbers with an absolute value
below 1e21 print all their digits without a decimal point. Other values print with
up to 15 significant digits and no trailing zeros, and use an exponent when they
are very large or very small. For example, `7 / 2` prints `3.5` and `0.1 + 0.2`
prints `0.3`.

Output is rounded but comparisons use the stored `double`. `0.1 + 0.2 == 0.3` is
therefore false even though both sides print `0.3`.

`print` evaluates every item before it writes. If an item fails, that statement
prints nothing.

### Limits

| Limit | Default | Rule |
| --- | --- | --- |
| Execution steps | 10,000,000 | One step per statement and per while condition evaluation. `--max-steps` changes it. The program fails when it needs one more step than allowed. |
| Runtime nesting depth | 1,000 | Blocks and expression nodes on the executed path count together. `DEPTH_LIMIT` changes it at build time. |

The parser has separate limits of 128 expression levels and 128 nested blocks, see
[precedence climbing and nesting limits](#precedence-climbing-and-nesting-limits).
The two counters measure different things. The parser counts grouping pairs and
gives leaves zero levels. The runtime counts active blocks and expression nodes
together, including leaves, but sees no grouping. A parsed program stays below the
runtime limit. The runtime check protects against trees built in other ways.
