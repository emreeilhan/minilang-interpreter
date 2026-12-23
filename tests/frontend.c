// Inspect values and ownership that the public --tokens output cannot expose.
#include "lexer.h"
#include <string.h>

static bool inspect(const Source *source, const char *mode) {
    if (!strcmp(mode, "read")) {
        if (source->data[source->length] != '\0') return false;
        return fwrite(source->data, 1, source->length, stdout) == source->length;
    }

    Diagnostic error;
    TokenList list;
    if (!lex(source, &list, &error)) {
        bool clean = list.count == 0 && list.items == NULL;
        tokens_free(&list);
        if (!clean || error.kind != LEXICAL_ERROR) return false;
        puts("lexical error, empty list");
        return true;
    }

    bool ok = list.count && list.items[list.count - 1].kind == TOK_EOF;
    if (!strcmp(mode, "dense")) {
        ok = ok && list.count == source->length + 1;
        for (size_t i = 0; ok && i < source->length; i++) {
            Token t = list.items[i];
            ok = t.kind == TOK_SEMICOLON && t.span.offset == i &&
                 t.span.length == 1 && t.span.line == 1 && t.span.column == i + 1;
        }
        if (ok) printf("%zu semicolons plus EOF\n", list.count - 1);
    } else if (!strcmp(mode, "values")) {
        for (size_t i = 0; i < list.count; i++) {
            Token t = list.items[i];
            if (t.kind == TOK_NUMBER) printf("%.17g\n", t.number);
            if (t.kind == TOK_STRING) {
                ok = ok && t.string.data[t.string.length] == '\0';
                fwrite(t.string.data, 1, t.string.length, stdout);
            }
        }
    } else if (!strcmp(mode, "spans")) {
        for (size_t i = 0; i < list.count; i++) {
            SourceSpan s = list.items[i].span;
            printf("%zu %zu %zu %zu\n", s.offset, s.length, s.line, s.column);
        }
    } else {
        ok = false;
    }
    tokens_free(&list);
    return ok;
}

int main(int argc, char **argv) {
    if (argc == 1) {
        printf("%zu\n", (size_t)SOURCE_LIMIT);
        return 0;
    }
    if (argc != 3) return 2;
    Source source;
    Diagnostic error;
    if (!source_read(argv[2], &source, &error)) {
        diagnostic_print(stderr, argv[2], &error, source.data, source.length, false);
        return 1;
    }
    bool ok = inspect(&source, argv[1]);
    source_free(&source);
    return ok ? 0 : 2;
}
