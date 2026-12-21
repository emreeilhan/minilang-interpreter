#ifndef ML_TOKEN_H
#define ML_TOKEN_H

#include "source.h"
#include <stdio.h>

typedef enum {
    TOK_LET, TOK_IF, TOK_ELSE, TOK_WHILE, TOK_PRINT,
    TOK_IDENTIFIER, TOK_NUMBER, TOK_STRING,
    TOK_LPAREN, TOK_RPAREN, TOK_LBRACE, TOK_RBRACE, TOK_COMMA, TOK_SEMICOLON,
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH,
    TOK_ASSIGN, TOK_EQUAL, TOK_NOT_EQUAL, TOK_LESS, TOK_LESS_EQUAL,
    TOK_GREATER, TOK_GREATER_EQUAL, TOK_AND, TOK_OR, TOK_NOT, TOK_EOF
} TokenKind;

typedef struct {
    TokenKind kind;
    SourceSpan span;
    union {
        double number;
        struct { char *data; size_t length; } string;
    };
} Token;

typedef struct {
    Token *items;
    size_t count;
} TokenList;

const char *token_name(TokenKind kind);
void tokens_free(TokenList *tokens);
void tokens_print(FILE *stream, const Source *source, const TokenList *tokens);

#endif
