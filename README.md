# MiniLang Interpreter

The CS3005 Systems Programming term project is to build a command-line interpreter for MiniLang in C. The lexer turns a source file into tokens, the parser builds an abstract syntax tree (AST), and the interpreter executes the AST.

## Team responsibilities

| Owner | Development | Testing and report |
| --- | --- | --- |
| Emre İlhan | File reading, lexer, token representation, parser, AST, and `--tokens` and `--ast` output | Lexer and parser tests. Report sections on tokens, grammar, and AST design. |
| Ufuk Şahin | Runtime environment, scope, variable management, AST execution, `print`, execution-step limit, and CLI | Runtime and limit tests, benchmark runner, and raw measurements. Report sections on scope and execution. |
| Both | Module interfaces, memory ownership, error format, and integration | Review each other's changes, run end-to-end tests, plan and analyze the performance experiments, and prepare the demo. |

The [module contracts](docs/module-contracts.md) define the interfaces shared by the lexer, parser, CLI, and runtime.

## Contributing

Changes to `main` need a pull request and one teammate’s approval. Link merged PRs in the contribution record.

## Releases

Add or update the root `VERSION` file in the release PR. When that change reaches `main`, GitHub Actions tags the merged commit. For example, `0.1.0` produces `v0.1.0`. Use a new version for each release.

## Command line

| Command | Behavior |
| --- | --- |
| `minilang program.ml` | Parse and execute the program |
| `minilang --tokens program.ml` | Display the tokens |
| `minilang --ast program.ml` | Display the abstract syntax tree |
| `minilang --check program.ml` | Check lexical and syntactic validity |
| `minilang --max-steps N program.ml` | Execute at most N steps. The default is 10,000,000. |
| `minilang --help` | Display usage |

Exit status is 0 on success and 1 on any error. Program output goes to stdout
and errors go to stderr.

The parser is not integrated yet. Until then `make` links
[tools/parser_stub.c](tools/parser_stub.c), so only `--tokens` and `--help`
complete successfully. The other modes stop with a message after scanning. To
integrate the parser, implement [parser.h](src/parser.h) and `ast_print`, then
point `PARSER` in the Makefile at `src/parser.c`.

## Frontend development

Run these commands from the repository root with a C11 compiler and Make.

~~~sh
make
make test
printf 'let x = 10;\nprint(x + 5);\n' > build/example.ml
./minilang --tokens build/example.ml
~~~

The `--tokens` mode prints original
lexemes and one EOF row after successful scanning. In string listings, raw
tabs appear as `\t` and other ASCII control bytes as `\xHH`. Source escapes and
decoded string values are unchanged. String tokens also store the
decoded bytes for the parser. The first error goes to stderr with exit status 1.

### Source size and storage

The default maximum is 1 MiB (1,048,576 bytes), inclusive. The assignment's
10,000-update example with LF endings uses 110,021 bytes for the declaration,
10,000 lines of x = x + 1; and the final print. The default leaves room for
longer identifiers and comments while bounding token storage. A file made
entirely of semicolons can produce one token per byte plus EOF. The byte limit
does not represent total interpreter memory use.

The reader starts with a 4 KiB payload buffer or the configured limit, whichever
is smaller. It doubles capacity as needed up to the limit. One extra byte detects
oversized input without loading the rest of the file. At EOF this space holds
the NUL terminator. Binary reads preserve byte offsets. CR, LF and CRLF each count as one line break.

For a different byte limit, rebuild all targets, for example with
~~~sh
make -B test CPPFLAGS=-DSOURCE_LIMIT=2097152
~~~
Run make -B test without the override to restore defaults. The lexer uses the
standard C numeric locale. Free the token list before releasing the source.

### Frontend test report

Run **make test** with Python 3.7+ installed. The interpreter and the test
probes are C11 programs. Python checks the exit code, stdout and stderr of
each case. Memory probe counts are checked against a minimum of 100. The frontend
probe checks decoded values,
spans, source bytes and cleanup that the token listing cannot show.

- [Case definitions](tests/frontend.py) include stable IDs and purposes.
- Each run writes inputs under **build/cases/** and results to
  **build/frontend-results.json**. The missing-file case deliberately has no input file.
- Long values are summarized by byte count and SHA-256 after comparison.
- Cases too large for a custom limit are marked SKIP, except reader tests that
  explicitly check rejection. Use the default limit for full coverage.

The shared diagnostic printer takes a path, diagnostic and optional source
buffer. It prints a bounded excerpt and caret for source errors, preserves
tabs and replaces non-printable or non-ASCII bytes with dots for byte alignment.

### Allocation checks and CI

The memory probe is part of `make test`. `build/test_memory` and
`build/test_runtime` redirect project calls to malloc, realloc and free through
the wrappers in [alloc_hooks.c](tests/alloc_hooks.c). The memory probe
counts live blocks for a complete print statement and an unterminated string.
After each baseline run it repeats the case once per allocation, forcing that
call to fail. Each failure must produce a resource-limit diagnostic and leave
zero live blocks after cleanup. The report records the number of failure
points in each probe's stdout. The probe builds the AST directly.

GitHub Actions runs the suite for pull requests (including stacked PRs) and
pushes to main. Jobs cover GCC, Clang and Clang with AddressSanitizer and
UndefinedBehaviorSanitizer on Linux. To repeat the sanitizer build locally:

~~~sh
make -B test CC=clang CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all'
~~~

## Runtime tests

`make test` also runs [tests/runtime.py](tests/runtime.py) and writes
**build/runtime-results.json** with the input, expected result, actual result and
status of each case. RUN cases execute correctly, RTE cases check runtime errors,
LIM cases check limits and cleanup, and CLI cases check the command line.

The runtime cases do not need a parser. [tests/runtime.c](tests/runtime.c) reads
trees in a prefix notation, such as `(let x (+ 1 2))` for `let x = 1 + 2;`. The
MiniLang lexer supplies the tokens, so error positions refer to the tree file.
