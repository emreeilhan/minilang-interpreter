#include "ast.h"
#include "lexer.h"
#include <string.h>

// The wrappers themselves must call the real allocator.
#undef malloc
#undef realloc
#undef free

static size_t calls, fail_at, live;

void *test_malloc(size_t size) {
    if (++calls == fail_at) return NULL;
    void *ptr = malloc(size);
    if (ptr) live++;
    return ptr;
}

void *test_realloc(void *ptr, size_t size) {
    if (++calls == fail_at) return NULL;
    // A failed realloc leaves the existing allocation with its caller.
    bool fresh = ptr == NULL;
    void *result = realloc(ptr, size);
    if (fresh && result) live++;
    return result;
}

void test_free(void *ptr) {
    if (ptr) live--;
    free(ptr);
}

// Build a print list directly from string tokens. Include a numeric item
// to exercise every AST builder without relying on a parser.
static bool build(Ast *ast, const TokenList *tokens, Diagnostic *error) {
    Stmt *print = ast_stmt(ast, STMT_PRINT, tokens->items[0].span, error);
    if (!print) return false;
    ast_append_stmt(&ast->program, print);
    for (size_t i = 0; i < tokens->count; i++) {
        const Token *t = &tokens->items[i];
        if (t->kind != TOK_STRING && t->kind != TOK_NUMBER) continue;
        PrintKind kind = t->kind == TOK_STRING ? PRINT_STRING : PRINT_EXPR;
        PrintItem *item = ast_print_item(ast, kind, t->span, error);
        if (!item) return false;
        if (kind == PRINT_STRING) {
            item->string.length = t->string.length;
            item->string.data = ast_copy(ast, t->string.data, t->string.length, t->span, error);
            if (!item->string.data) return false;
        } else {
            item->expr = ast_expr(ast, EXPR_NUMBER, t->span, error);
            if (!item->expr) return false;
            item->expr->number = t->number;
        }
        ast_append_item(&print->print, item);
    }
    return true;
}

static bool exercise(const char *path, size_t failure, bool malformed) {
    Source source = {0};
    TokenList tokens = {0};
    Ast ast = {0};
    Diagnostic error = {0};
    calls = 0;
    fail_at = failure;
    bool ok = source_read(path, &source, &error) &&
              lex(&source, &tokens, &error) &&
              build(&ast, &tokens, &error);
    ast_free(&ast);
    tokens_free(&tokens);
    source_free(&source);

    bool expected = malformed ? !ok && error.kind == LEXICAL_ERROR : ok;
    if (failure) expected = !ok && calls == failure && error.kind == RESOURCE_ERROR;
    if (expected && live == 0) return true;
    fprintf(stderr, "failure point %zu, calls %zu, live blocks %zu, diagnostic %s\n",
            failure, calls, live, error.message);
    return false;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    bool malformed = !strcmp(argv[1], "malformed");
    if (!exercise(argv[2], 0, malformed)) return 1;
    // Measure once, then fail each allocation in turn, including realloc.
    size_t total = calls;
    if (!total) return 1;
    for (size_t i = 1; i <= total; i++) {
        if (!exercise(argv[2], i, malformed)) return 1;
    }
    printf("%zu\n", total);
    return 0;
}
