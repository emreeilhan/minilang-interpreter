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

## Frontend development

Run these commands from the repository root with a C11 compiler and Make.

~~~sh
make
make test
printf 'let x = 10;\nprint(x + 5);\n' > build/example.ml
./minilang --tokens build/example.ml
~~~

The temporary driver in tools/tokens.c supports only --tokens. It prints original
lexemes and one EOF row after successful scanning. String tokens also store the
decoded bytes for the parser. The first error goes to stderr with exit status 1.
Parsing and execution are not implemented yet.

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
the NUL terminator. Binary reads preserve byte offsets, including CRLF.

For a different byte limit, rebuild all targets, for example with
~~~sh
make -B test CPPFLAGS=-DSOURCE_LIMIT=2097152
~~~
Run make -B test without the override to restore defaults. The lexer uses the
standard C numeric locale. Free the token list before releasing the source.

### Frontend test report

Run **make test** with Python 3.7+ installed. The interpreter and the test
probe are C11 programs. Python drives each case independently and compares
exit codes, stdout and stderr byte for byte. The probe checks decoded values,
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
