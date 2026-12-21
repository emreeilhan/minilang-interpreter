#ifndef ML_PARSER_H
#define ML_PARSER_H

#include "ast.h"

// Start with Ast ast = {0}. On success the caller owns the complete tree and
// may free the tokens. On failure the parser has already freed the tree.
bool parse(const Source *source, const TokenList *tokens, Ast *ast, Diagnostic *error);

#endif
