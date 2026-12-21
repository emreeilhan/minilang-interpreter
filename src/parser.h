#ifndef ML_PARSER_H
#define ML_PARSER_H

#include "ast.h"

#define MAX_EXPR_DEPTH 128
#define MAX_BLOCK_DEPTH 128

// Pass the original source and its complete lexer output, including EOF.
// On success the caller owns the AST. On failure out is empty.
bool parse(const Source *source, const TokenList *tokens, Ast *out, Diagnostic *error);

#endif
