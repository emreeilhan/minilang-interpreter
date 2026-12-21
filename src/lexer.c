#include "lexer.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>

_Static_assert(SOURCE_LIMIT > 0 && SOURCE_LIMIT < SIZE_MAX / sizeof(Token),
               "source limit must fit the worst-case token list");

typedef struct {
    const char *data;
    size_t length, pos, line, column;
    Diagnostic *error;
} Lexer;

static SourceSpan here(const Lexer *l) {
    return (SourceSpan){l->pos, 0, l->line, l->column};
}

static bool fail(Lexer *l, ErrorKind kind, SourceSpan span, const char *format, ...) {
    if (!span.length && span.offset < l->length) span.length = 1;
    *l->error = (Diagnostic){.kind = kind, .span = span};
    va_list args;
    va_start(args, format);
    vsnprintf(l->error->message, sizeof l->error->message, format, args);
    va_end(args);
    return false;
}

static char peek(const Lexer *l) {
    return l->pos < l->length ? l->data[l->pos] : '\0';
}

static char advance(Lexer *l) {
    char c = l->data[l->pos++];
    if (c == '\r') {
        if (peek(l) == '\n') l->pos++;
        c = '\n';
    }
    if (c == '\n') {
        l->line++;
        l->column = 1;
    } else {
        l->column++;
    }
    return c;
}

static bool match(Lexer *l, char expected) {
    if (peek(l) != expected) return false;
    advance(l);
    return true;
}

static bool digit(char c) {
    return c >= '0' && c <= '9';
}

static bool letter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static TokenKind identifier(Lexer *l, size_t start) {
    static const struct { const char *word; TokenKind kind; } keywords[] = {
        {"let", TOK_LET}, {"if", TOK_IF}, {"else", TOK_ELSE},
        {"while", TOK_WHILE}, {"print", TOK_PRINT}
    };
    while (letter(peek(l)) || digit(peek(l))) advance(l);
    size_t n = l->pos - start;
    for (size_t i = 0; i < sizeof keywords / sizeof *keywords; i++) {
        if (strlen(keywords[i].word) == n && !memcmp(l->data + start, keywords[i].word, n))
            return keywords[i].kind;
    }
    return TOK_IDENTIFIER;
}

static bool number(Lexer *l, Token *t) {
    while (digit(peek(l))) advance(l);
    if (peek(l) == '.') {
        SourceSpan point = here(l);
        advance(l);
        if (!digit(peek(l)))
            return fail(l, LEXICAL_ERROR, point, "expected digits after decimal point.");
        while (digit(peek(l))) advance(l);
    }
    if (letter(peek(l)) || peek(l) == '.')
        return fail(l, LEXICAL_ERROR, here(l), "invalid numeric literal.");

    errno = 0;
    char *end;
    double value = strtod(l->data + t->span.offset, &end);
    if (end != l->data + l->pos || !isfinite(value) || (errno == ERANGE && value == 0))
        return fail(l, LEXICAL_ERROR, t->span, "number outside double range.");
    t->kind = TOK_NUMBER;
    t->number = value;
    return true;
}

static bool string_literal(Lexer *l, Token *t) {
    size_t start = l->pos;
    while (l->pos < l->length && peek(l) != '"') {
        if (peek(l) == '\\') {
            SourceSpan escape = here(l);
            advance(l);
            if (l->pos == l->length)
                return fail(l, LEXICAL_ERROR, escape, "incomplete escape at end of file.");
            unsigned char c = (unsigned char)peek(l);
            if (c >= 32 && c <= 126 && !strchr("nt\"\\", c))
                return fail(l, LEXICAL_ERROR, escape, "invalid escape sequence '\\%c'.", c);
            if (c < 32 || c > 126)
                return fail(l, LEXICAL_ERROR, escape, "invalid escape byte 0x%02X.", (unsigned)c);
        }
        if (!peek(l)) return fail(l, LEXICAL_ERROR, here(l), "embedded NUL byte in string.");
        if (peek(l) == '\r' || peek(l) == '\n')
            return fail(l, LEXICAL_ERROR, here(l), "newline in string. Use \\n instead.");
        advance(l);
    }
    if (!match(l, '"'))
        return fail(l, LEXICAL_ERROR, t->span, "unterminated string.");

    // Allocate only the raw string length plus a terminator, then decode.
    char *decoded = malloc(l->pos - start);
    if (!decoded) return fail(l, RESOURCE_ERROR, t->span, "cannot allocate string.");
    size_t n = 0;
    for (size_t i = start; i < l->pos - 1; i++) {
        char c = l->data[i];
        if (c == '\\') {
            c = l->data[++i];
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
        }
        decoded[n++] = c;
    }
    decoded[n] = '\0';
    t->kind = TOK_STRING;
    t->string.data = decoded;
    t->string.length = n;
    return true;
}

static void skip_trivia(Lexer *l) {
    for (;;) {
        if (peek(l) && strchr(" \t\r\n\v\f", peek(l))) {
            advance(l);
        } else if (peek(l) == '/' && l->pos + 1 < l->length && l->data[l->pos + 1] == '/') {
            while (peek(l) && peek(l) != '\n' && peek(l) != '\r') advance(l);
        } else {
            return;
        }
    }
}

static bool scan(Lexer *l, Token *t) {
    if (l->pos == l->length) {
        t->kind = TOK_EOF;
        return true;
    }
    char c = advance(l);
    if (letter(c)) {
        t->kind = identifier(l, t->span.offset);
        return true;
    }
    if (digit(c)) return number(l, t);
    switch (c) {
        case '"': return string_literal(l, t);
        case '(': t->kind = TOK_LPAREN; break;
        case ')': t->kind = TOK_RPAREN; break;
        case '{': t->kind = TOK_LBRACE; break;
        case '}': t->kind = TOK_RBRACE; break;
        case ',': t->kind = TOK_COMMA; break;
        case ';': t->kind = TOK_SEMICOLON; break;
        case '+': t->kind = TOK_PLUS; break;
        case '-': t->kind = TOK_MINUS; break;
        case '*': t->kind = TOK_STAR; break;
        case '/': t->kind = TOK_SLASH; break;
        case '=': t->kind = match(l, '=') ? TOK_EQUAL : TOK_ASSIGN; break;
        case '!': t->kind = match(l, '=') ? TOK_NOT_EQUAL : TOK_NOT; break;
        case '<': t->kind = match(l, '=') ? TOK_LESS_EQUAL : TOK_LESS; break;
        case '>': t->kind = match(l, '=') ? TOK_GREATER_EQUAL : TOK_GREATER; break;
        case '&':
            if (!match(l, '&')) return fail(l, LEXICAL_ERROR, t->span, "expected &&.");
            t->kind = TOK_AND;
            break;
        case '|':
            if (!match(l, '|')) return fail(l, LEXICAL_ERROR, t->span, "expected ||.");
            t->kind = TOK_OR;
            break;
        case '\0': return fail(l, LEXICAL_ERROR, t->span, "embedded NUL byte.");
        default:
            if (c >= 32 && c <= 126)
                return fail(l, LEXICAL_ERROR, t->span, "unexpected character '%c'.", c);
            return fail(l, LEXICAL_ERROR, t->span, "unexpected byte 0x%02X.", (unsigned)(unsigned char)c);
    }
    return true;
}

// Reserve the next slot. Each remaining byte yields at most one token, plus EOF.
static bool token_list_reserve(TokenList *list, size_t *capacity, size_t remaining) {
    if (list->count < *capacity) return true;
    size_t next = *capacity ? *capacity * 2 : 32;
    size_t bound = list->count + remaining + 1;
    if (next > bound) next = bound;
    Token *items = realloc(list->items, next * sizeof *items);
    if (!items) return false;
    list->items = items;
    *capacity = next;
    return true;
}

bool lex(const Source *source, TokenList *out, Diagnostic *error) {
    Lexer l = {source->data, source->length, 0, 1, 1, error};
    *out = (TokenList){0};
    if (source->length > SOURCE_LIMIT)
        return fail(&l, RESOURCE_ERROR, here(&l), "source too large.");

    size_t capacity = 0;
    for (;;) {
        skip_trivia(&l);
        if (!token_list_reserve(out, &capacity, l.length - l.pos)) {
            tokens_free(out);
            return fail(&l, RESOURCE_ERROR, here(&l), "cannot grow token list.");
        }
        Token t = {.span = here(&l)};
        if (!scan(&l, &t)) {
            tokens_free(out);
            return false;
        }
        t.span.length = l.pos - t.span.offset;
        out->items[out->count++] = t;
        if (t.kind == TOK_EOF) return true;
    }
}
