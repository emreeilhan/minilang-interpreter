#include "token.h"
#include <stdlib.h>

static const char *const names[] = {
    [TOK_LET] = "LET",
    [TOK_IF] = "IF",
    [TOK_ELSE] = "ELSE",
    [TOK_WHILE] = "WHILE",
    [TOK_PRINT] = "PRINT",
    [TOK_IDENTIFIER] = "IDENTIFIER",
    [TOK_NUMBER] = "NUMBER",
    [TOK_STRING] = "STRING",
    [TOK_LPAREN] = "LPAREN",
    [TOK_RPAREN] = "RPAREN",
    [TOK_LBRACE] = "LBRACE",
    [TOK_RBRACE] = "RBRACE",
    [TOK_COMMA] = "COMMA",
    [TOK_SEMICOLON] = "SEMICOLON",
    [TOK_PLUS] = "PLUS",
    [TOK_MINUS] = "MINUS",
    [TOK_STAR] = "STAR",
    [TOK_SLASH] = "SLASH",
    [TOK_ASSIGN] = "ASSIGN",
    [TOK_EQUAL] = "EQUAL",
    [TOK_NOT_EQUAL] = "NOT_EQUAL",
    [TOK_LESS] = "LESS",
    [TOK_LESS_EQUAL] = "LESS_EQUAL",
    [TOK_GREATER] = "GREATER",
    [TOK_GREATER_EQUAL] = "GREATER_EQUAL",
    [TOK_AND] = "AND",
    [TOK_OR] = "OR",
    [TOK_NOT] = "NOT",
    [TOK_EOF] = "EOF",
};

_Static_assert(sizeof names / sizeof *names == TOK_EOF + 1, "missing token name");

void tokens_free(TokenList *tokens) {
    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->items[i].kind == TOK_STRING)
            free(tokens->items[i].string.data);
    }
    free(tokens->items);
    *tokens = (TokenList){0};
}

void tokens_print(FILE *stream, const Source *source, const TokenList *tokens) {
    fprintf(stream, "%-9s%-9s%-15s%s\n", "Line", "Column", "Type", "Value");
    for (size_t i = 0; i < tokens->count; i++) {
        const Token *token = &tokens->items[i];
        SourceSpan s = token->span;
        fprintf(stream, "%-9zu%-9zu%-*s", s.line, s.column, s.length ? 15 : 0, names[token->kind]);
        if (s.length) {
            fwrite(source->data + s.offset, 1, s.length, stream);
        }
        fputc('\n', stream);
    }
}
