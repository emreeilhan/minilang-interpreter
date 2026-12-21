#include "source.h"
#include <stdio.h>
#include <stdlib.h>

bool source_read(const char *path, Source *out, Diagnostic *error) {
    *out = (Source){0};
    FILE *file = fopen(path, "rb");
    if (!file) {
        *error = (Diagnostic){FILE_ERROR, {0}, "could not open file."};
        return false;
    }

    size_t capacity = SOURCE_LIMIT < 4096 ? SOURCE_LIMIT : 4096;
    size_t length = 0;
    char *data = NULL;
    for (;;) {
        // Probe one byte beyond capacity. At EOF this slot holds the terminator.
        char *grown = realloc(data, capacity + 1);
        if (!grown) {
            *error = (Diagnostic){RESOURCE_ERROR, {0}, "cannot allocate source buffer."};
            break;
        }
        data = grown;
        length += fread(data + length, 1, capacity + 1 - length, file);
        if (ferror(file)) {
            *error = (Diagnostic){FILE_ERROR, {0}, "could not read file."};
            break;
        }
        if (length <= capacity) {
            if (fclose(file) != 0) {
                free(data);
                *error = (Diagnostic){FILE_ERROR, {0}, "could not close file."};
                return false;
            }
            data[length] = '\0';
            *out = (Source){data, length};
            return true;
        }
        if (capacity == SOURCE_LIMIT) {
            *error = (Diagnostic){.kind = RESOURCE_ERROR};
            snprintf(error->message, sizeof error->message,
                     "source exceeds %zu bytes.", capacity);
            break;
        }
        capacity = capacity > SOURCE_LIMIT / 2 ? SOURCE_LIMIT : capacity * 2;
    }
    fclose(file);
    free(data);
    return false;
}

void source_free(Source *source) {
    free((void *)source->data);
    *source = (Source){0};
}
