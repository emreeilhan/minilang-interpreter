# MiniLang module contracts

Emre owns the source reader, lexer, parser, and AST. Ufuk owns the CLI and runtime. The parser hands the runtime a complete program AST. Until the parser is ready, the runtime can use hand-built ASTs that follow these contracts.

## Build

MiniLang targets C11. Run `make` from the repository root to build the interpreter.

## Source positions

The source reader provides an immutable byte buffer and its length. A `SourceSpan` stores a zero-based byte offset and length, plus the one-based line and byte column of the start. Its byte range is half-open. A tab advances one column. A line feed or CRLF sequence advances one line and resets the column to one. EOF has zero length at the end of the buffer.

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
