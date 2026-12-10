# MiniLang Interpreter

The CS3005 Systems Programming term project is to build a command-line interpreter for MiniLang in C. The lexer turns a source file into tokens, the parser builds an abstract syntax tree (AST), and the interpreter executes the AST.

## Team responsibilities

| Owner | Development | Testing and report |
| --- | --- | --- |
| Emre İlhan | File reading, lexer, token representation, parser, AST, and `--tokens` and `--ast` output | Lexer and parser tests. Report sections on tokens, grammar, and AST design. |
| Ufuk Şahin | Runtime environment, scope, variable management, AST execution, `print`, execution-step limit, and CLI | Runtime and limit tests, benchmark runner, and raw measurements. Report sections on scope and execution. |
| Both | Module interfaces, memory ownership, error format, and integration | Review each other's changes, run end-to-end tests, plan and analyze the performance experiments, and prepare the demo. |

## Git workflow

1. Start each task on a new branch from the latest `main`.
2. Open a pull request targeting `main`. Describe the changes and the checks you ran.
3. Get approval from the other team member and resolve all review threads. Get a fresh approval after updating the reviewed changes.
4. Merge the pull request using a merge commit and add its link to the contribution record.
