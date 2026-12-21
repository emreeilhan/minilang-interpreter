#include "lexer.h"
#include "parser.h"
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[1], "--tokens") && strcmp(argv[1], "--check"))) {
        fprintf(stderr, "Usage: %s (--tokens | --check) program.ml\n", argv[0]);
        return 1;
    }
    const char *path = argv[2];
    Diagnostic error;
    Source source;
    TokenList tokens = {0};
    Ast ast = {0};
    bool ok = source_read(path, &source, &error) && lex(&source, &tokens, &error);
    if (ok) {
        if (!strcmp(argv[1], "--tokens")) tokens_print(stdout, &source, &tokens);
        else ok = parse(&source, &tokens, &ast, &error);
    }
    if (!ok) diagnostic_print(stderr, path, &error, source.data, source.length);
    tokens_free(&tokens);
    ast_free(&ast);
    source_free(&source);
    return !ok || fflush(stdout) || ferror(stdout) ? 1 : 0;
}
