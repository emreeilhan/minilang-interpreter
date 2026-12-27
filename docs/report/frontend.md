# MiniLang front end

## From source bytes to tokens

Use `--tokens` to inspect the lexer’s output and `--ast` to see how the parser groups the tokens.

Both minus signs have the same token kind. Which one becomes the root of the expression?

~~~minilang
let n = 10;
print("Score", n - 2 * 3 - 1);
~~~

### Reading a bounded source file

The [source reader](../../src/source.c) opens files in binary mode to preserve byte offsets. Its 4 KiB buffer doubles up to 1 MiB. One extra byte distinguishes an exact fit from an oversized file and holds the terminator at EOF. The lexer uses the byte count so an embedded zero cannot truncate the input. The default caps the source at about 9.5 times the size of the largest program in Experiment A (110,021 bytes), leaving room for larger inputs. The cap excludes heap space for the program’s 60,011 tokens and 40,005 AST nodes.

### Preserving spelling and position

The [lexer](../../src/lexer.c) appends [tokens](../../src/token.h) to a dynamic array. Doubling capacity gives amortized constant-time appends. Since resizing can move the array, the parser takes pointers only after scanning ends. The lexer reads a whole name to distinguish `letter` from `let` and checks the next byte to distinguish `=` from `==`.

Each token has a kind and a source span. The span records a zero-based byte offset, length, and one-based line and byte column. The lexer tracks positions through comments and whitespace, counting CRLF as two bytes and one line break.

*Selected tokens from the example, with an LF after each line. Byte ranges exclude the upper bound.*

| Spelling | Token kind | Byte range | Line | Column |
| --- | --- | --- | ---: | ---: |
| `10` | NUMBER | [8, 10) | 1 | 9 |
| `"Score"` | STRING | [18, 25) | 2 | 7 |
| `n` | IDENTIFIER | [27, 28) | 2 | 16 |
| `-` | MINUS | [29, 30) | 2 | 18 |
| `*` | STAR | [33, 34) | 2 | 22 |
| `-` | MINUS | [37, 38) | 2 | 26 |
| End of file | EOF | [43, 43) | 3 | 1 |

The 43 bytes yield 19 tokens including EOF. An identifier’s span locates its spelling in the source, saving a copy during scanning. A C `union` saves space by storing either a `double` or a string pointer and length. The token kind selects the valid member. A string token owns the decoded bytes, while `--tokens` uses the span to show escapes such as `\n`.

## Grammar and parsing strategy

Recursive descent fits MiniLang because one token selects each statement without backtracking. The [parser](../../src/parser.c) sees `let` for a declaration, an identifier for an assignment or `{` for a block. The block parser calls the statement routine until it reaches `}`. This also handles nested blocks.

### Assignment and print items

Quotes denote literal tokens. Braces enclose a sequence that can repeat zero or more times.

~~~text
declaration = "let" IDENTIFIER "=" expression ";"
assignment  = IDENTIFIER "=" expression ";"
printStmt   = "print" "(" item { "," item } ")" ";"
item        = STRING | expression
~~~

Declarations and assignments share a helper for the name, equals sign, value and semicolon. An expression cannot consume an assignment sign, so `a = b = 5;` fails at the second `=`. A print list requires at least one item. A string can stand alone there but cannot be an arithmetic operand.

### Why multiplication binds first

Precedence climbing lets one loop handle all six binary levels. We assign priorities in one function, from logical OR (1) through logical AND, equality, ordering and additive operators to multiplicative operators (6). After reading the left operand, the loop accepts an operator if its priority meets the current minimum, initially 1.

*Decisions while parsing the expression in the score program.*

| Operator | Priority | Parser decision |
| --- | ---: | --- |
| First `-` | 5 | Read the right operand with minimum 6. |
| `*` | 6 | Accept the product. Read `3` with minimum 7. |
| Second `-` | 5 | Priority 5 falls below both 7 and 6. The outer loop finishes the first subtraction, then accepts the second. |

For priority *p*, the right operand starts at *p* + 1. An equal priority therefore stays in the outer loop, making binary operators left-associative. Prefix operators use minimum 7, so `!-n` groups as `!(-n)`. Parentheses restart the minimum at 1.

### How we limit nesting

We cap nesting at 128 levels to keep C stack use bounded during parsing and tree traversal. Blocks and expressions have separate limits, so a nested block retains the full expression budget. Leaves cost zero levels. Each operator or grouping pair adds one. For example, `print(1);` and `print((1));` have identical trees but expression depths of zero and one. We check depth on descent and track subtree height to catch long sums built in a loop.

## What the syntax tree retains

Grouping the last subtraction moves the root from the second minus sign to the first.

![Expression trees for the original and grouped versions of the score program](expression-trees.svg)

*With n = 10, the left tree computes (10 − 6) − 1 and the right tree computes 10 − (6 − 1).*

### Representation and node counts

The AST uses [tagged unions](../../src/ast.h) for expressions, statements and print items. The tag selects the valid fields. A binary node holds an operator and two ordered child pointers. A variable node stores a name and position. The runtime looks up its value on each visit.

A `while` node holds a condition and body. An `if` node stores null for a missing `else` and a block for `else {}`. Blocks and print lists keep head and tail pointers for constant-time appends.

Grouping widens the child’s span but preserves the operator position for diagnostics. We checked both trees with `--ast` and the [benchmark counters](../../tools/bench.c).

| Expression | Tokens including EOF | AST nodes | Output |
| --- | ---: | ---: | --- |
| `n - 2 * 3 - 1` | 19 | 12 | Score 3 |
| `n - (2 * 3 - 1)` | 21 | 12 | Score 5 |

Each total includes the declaration and initializer (2), print statement and items (3), leaves (4) and operators (3). The program wrapper and text copies do not count.

### What changes in the experiments

In [Experiment A](../../experiments/workloads.py), each `x = x + 1;` adds six tokens and four nodes (assignment, addition, variable and number), increasing parsing work. In B only the loop bound changes. The parser builds the body once, and the interpreter revisits it on each iteration.

| Experiment | Input size | Tokens including EOF | AST nodes |
| --- | ---: | ---: | ---: |
| A (assignments) | 100 | 611 | 405 |
| A (assignments) | 1,000 | 6,011 | 4,005 |
| A (assignments) | 10,000 | 60,011 | 40,005 |
| B (iterations) | 1,000 / 10,000 / 100,000 | 36 | 20 |

## Ownership, diagnostics and verification

### Releasing a partially built tree

The parser copies identifier names and decoded strings into storage owned by the AST. The [command-line driver](../../src/main.c) can therefore release the token list immediately after parsing. It keeps the source for diagnostic excerpts. Runtime bindings borrow names from the tree, so execution releases those bindings before the driver frees the AST.

A syntax error can occur after a node has been allocated but before its parent points to it. Traversing only the completed tree would miss that allocation. Our [AST allocator](../../src/ast.c) links each allocation into a separate list as soon as it succeeds. On failure, `ast_free` walks the list iteratively and resets the tree. This costs one aligned header per allocation and avoids recursive cleanup. Allocating nodes in larger blocks could reduce allocation overhead if profiling shows it matters.

### When an error stops execution

We used `print("ready");` as the first line of two files. Both errors point to line 2, column 9. Only one program prints its first line.

| Second line | `--check` exit | Run exit | Standard output |
| --- | ---: | ---: | --- |
| `let n = ;` | 1 | 1 | None |
| `print(1 / 0);` | 0 | 1 | ready |

The missing expression prevents the parser from delivering a complete tree. The division is syntactically valid, so the runtime reaches it after printing `ready`. Both diagnostics go to standard error.

### Testing the design

At revision [737ce45](https://github.com/emreeilhan/minilang-interpreter/commit/737ce45105e9e80154e8fbfc08e9b217729eef7a), all 134 [front-end cases](../../tests/frontend.py) passed on macOS arm64 with GCC 16.2 and again with Apple Clang 21 using AddressSanitizer and UndefinedBehaviorSanitizer. From the repository root, run `make -B test` with default limits and inspect `build/frontend-results.json` for individual results.

PAR-018 checks all 144 ordered pairs of binary operators. REF-001 through REF-010 compare 5,000 trees against an independent [two-stack parser](../../tests/expression_reference.py) using seed 44. Tree comparison detects grouping errors even when values agree. DEP-1A through DEP-7B test acceptance at depth 128 and rejection at 129.

The [memory tests](../../tests/memory.c) forced each allocation call to fail in turn for three inputs. MEM-001 covered a complete program (310 calls), MEM-002 an unterminated string (107) and MEM-003 an incomplete declaration (322). Each of the 739 injected failures per build produced a resource-limit diagnostic and left zero tracked allocations after cleanup.
