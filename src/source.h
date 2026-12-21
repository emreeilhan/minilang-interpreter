#ifndef ML_SOURCE_H
#define ML_SOURCE_H

#include <stdbool.h>
#include "diagnostic.h"

#ifndef SOURCE_LIMIT
#define SOURCE_LIMIT (1024u * 1024u)
#endif

typedef struct {
    const char *data;
    size_t length;
} Source;

bool source_read(const char *path, Source *out, Diagnostic *error);
void source_free(Source *source);

#endif
