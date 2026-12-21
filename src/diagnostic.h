#ifndef ML_DIAGNOSTIC_H
#define ML_DIAGNOSTIC_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    size_t offset, length, line, column;
} SourceSpan;

typedef enum {
    FILE_ERROR, LEXICAL_ERROR, SYNTAX_ERROR, RUNTIME_ERROR, RESOURCE_ERROR
} ErrorKind;

typedef struct {
    ErrorKind kind;
    SourceSpan span; // line == 0 for file-level errors
    char message[256];
} Diagnostic;

void diagnostic_print(FILE *stream, const char *path, const Diagnostic *error,
                      const char *data, size_t length);

#endif
