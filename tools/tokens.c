#include "lexer.h"
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 3 || strcmp(argv[1], "--tokens")) {
        fprintf(stderr, "Usage: %s --tokens program.ml\n", argv[0]);
        return 1;
    }
    const char *path = argv[2];
    Diagnostic error;
    Source source;
    TokenList tokens;
    if (!source_read(path, &source, &error) || !lex(&source, &tokens, &error)) {
        diagnostic_print(stderr, path, &error, source.data, source.length);
        source_free(&source);
        return 1;
    }
    tokens_print(stdout, &source, &tokens);
    tokens_free(&tokens);
    source_free(&source);
    return fflush(stdout) || ferror(stdout) ? 1 : 0;
}
