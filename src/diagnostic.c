#include "diagnostic.h"

static const char *category(ErrorKind kind) {
    switch (kind) {
        case FILE_ERROR: return "File error";
        case LEXICAL_ERROR: return "Lexical error";
        case SYNTAX_ERROR: return "Syntax error";
        case RUNTIME_ERROR: return "Runtime error";
        case RESOURCE_ERROR: return "Resource-limit error";
    }
    return "Error";
}

void diagnostic_print(FILE *stream, const char *path, const Diagnostic *error,
                      const char *data, size_t length) {
    SourceSpan span = error->span;
    fprintf(stream, "%s", path);
    if (span.line) fprintf(stream, ":%zu:%zu", span.line, span.column);
    fprintf(stream, ": %s: %s\n", category(error->kind), error->message);
    if (!span.line || !data || span.offset > length) return;

    // Bound the excerpt even for a single very long line.
    size_t start = span.offset, end = span.offset;
    while (start && span.offset - start < 60 && data[start - 1] != '\n') start--;
    while (end < length && end - span.offset < 60 && data[end] != '\n') end++;
    if (end > start && data[end - 1] == '\r') end--;
    for (size_t i = start; i < end; i++) {
        unsigned char c = (unsigned char)data[i];
        fputc(c == '\t' || (c >= 32 && c <= 126) ? c : '.', stream);
    }
    fputc('\n', stream);
    for (size_t i = start; i < span.offset; i++)
        fputc(data[i] == '\t' ? '\t' : ' ', stream);
    fputs("^\n", stream);
}
