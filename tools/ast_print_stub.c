// Temporary stand-in so the CLI links before src/ast.c implements ast_print.
// Remove this file and AST_PRINT from the Makefile when the display is added.
#include "ast.h"

void ast_print(FILE *stream, const Ast *ast) {
    (void)ast;
    fputs("AST display is not implemented yet.\n", stream);
}
