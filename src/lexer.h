#ifndef ML_LEXER_H
#define ML_LEXER_H

#include "token.h"

// Source data must have a NUL terminator at data[length] and must outlive all lexeme reads. On failure out is empty.
bool lex(const Source *source, TokenList *out, Diagnostic *error);

#endif
