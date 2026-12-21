#include "parser.h"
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

static bool exercise(const char *path, size_t failure, const char *mode) {
    Source source = {0};
    TokenList tokens = {0};
    Ast ast = {0};
    Diagnostic error = {0};
    calls = 0;
    fail_at = failure;
    bool ok = source_read(path, &source, &error) &&
              lex(&source, &tokens, &error) &&
              parse(&source, &tokens, &ast, &error);
    bool empty = !ast.allocations && !ast.program.first && !ast.program.last && !ast.node_count;
    ast_free(&ast);
    tokens_free(&tokens);
    source_free(&source);

    bool expected = ok;
    if (!strcmp(mode, "malformed")) expected = !ok && error.kind == LEXICAL_ERROR;
    if (!strcmp(mode, "syntax")) expected = !ok && error.kind == SYNTAX_ERROR;
    if (failure) expected = !ok && calls == failure && error.kind == RESOURCE_ERROR;
    if (expected && (ok || empty) && live == 0) return true;
    fprintf(stderr, "failure point %zu, calls %zu, live blocks %zu, diagnostic %s\n",
            failure, calls, live, error.message);
    return false;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    if (!exercise(argv[2], 0, argv[1])) return 1;
    // Measure once, then fail each allocation in turn, including realloc.
    size_t total = calls;
    if (!total) return 1;
    for (size_t i = 1; i <= total; i++) {
        if (!exercise(argv[2], i, argv[1])) return 1;
    }
    printf("%zu\n", total);
    return 0;
}
