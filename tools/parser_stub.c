// Temporary stand-in so the CLI builds before src/parser.c exists. Remove this
// file and add src/parser.c to the Makefile when the parser is integrated.
#include "parser.h"

bool parse(const Source *source, const TokenList *tokens, Ast *ast, Diagnostic *error) {
    (void)source;
    (void)tokens;
    (void)ast;
    *error = (Diagnostic){RESOURCE_ERROR, {0}, "this build does not include the parser yet."};
    return false;
}

void ast_print(FILE *stream, const Ast *ast) {
    (void)stream;
    (void)ast;
}
