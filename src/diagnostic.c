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

static bool line_break(char c) {
    return c == '\r' || c == '\n';
}

void diagnostic_print(FILE *stream, const char *path, const Diagnostic *error,
                      const char *data, size_t length, bool color) {
    const char *red = color ? "\033[31m" : "", *reset = color ? "\033[0m" : "";
    SourceSpan span = error->span;
    fprintf(stream, "%s", path);
    if (span.line) fprintf(stream, ":%zu:%zu", span.line, span.column);
    fprintf(stream, ": %s%s:%s %s\n", red, category(error->kind), reset, error->message);
    if (!span.line || !data || span.offset > length) return;

    // Bound the excerpt even for a single very long line.
    size_t start = span.offset, end = span.offset;
    while (start && span.offset - start < 60 && !line_break(data[start - 1])) start--;
    while (end < length && end - span.offset < 60 && !line_break(data[end])) end++;
    int margin = fprintf(stream, "%5zu", span.line);
    fputs(" | ", stream);
    for (size_t i = start; i < end; i++) {
        unsigned char c = (unsigned char)data[i];
        fputc(c == '\t' || (c >= 32 && c <= 126) ? c : '.', stream);
    }
    // Both lines share the margin and the tabs, so the caret stays aligned.
    fprintf(stream, "\n%*s | ", margin > 0 ? margin : 0, "");
    for (size_t i = start; i < span.offset; i++)
        fputc(data[i] == '\t' ? '\t' : ' ', stream);
    fprintf(stream, "%s^%s\n", red, reset);
}
