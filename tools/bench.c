// Time the interpreter stages for one source file.
//
//   bench FILE FRONT EXECUTE   print one CSV row (see COLUMNS in experiments/run.py)
//   bench --info               print the compiler, its flags and the timer resolution
//
// FRONT is the number of times the source is scanned and parsed inside one timed
// interval, EXECUTE the number of times its tree is executed. Repeating short stages
// keeps them well above the timer resolution. Reading the file, freeing results and
// writing the CSV row are never timed.
#define _POSIX_C_SOURCE 200809L
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef BUILD_FLAGS
#define BUILD_FLAGS "unknown"
#endif

typedef struct {
    uint64_t lex, parse, execute; // nanoseconds for all repetitions
    uint64_t steps;               // per program, like the two counts below
    size_t tokens, nodes;
} Measurement;

static uint64_t now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

// tokens and asts hold front empty slots. Every result stays alive until its
// stage has been timed, so no free call falls inside an interval.
static bool measure(const Source *source, TokenList *tokens, Ast *asts, size_t front,
                    size_t execute, FILE *out, Measurement *m, Diagnostic *error) {
    bool ok = true;
    uint64_t start = now();
    for (size_t i = 0; ok && i < front; i++) ok = lex(source, &tokens[i], error);
    m->lex = now() - start;

    start = now();
    for (size_t i = 0; ok && i < front; i++) ok = parse(source, &tokens[i], &asts[i], error);
    m->parse = now() - start;

    start = now();
    for (size_t i = 0; ok && i < execute; i++)
        ok = interpret(&asts[0], out, DEFAULT_MAX_STEPS, &m->steps, error);
    m->execute = now() - start;

    m->tokens = tokens[0].count;
    m->nodes = asts[0].node_count;
    for (size_t i = 0; i < front; i++) {
        tokens_free(&tokens[i]);
        ast_free(&asts[i]);
    }
    return ok;
}

static int info(void) {
    struct timespec resolution;
    clock_getres(CLOCK_MONOTONIC, &resolution);
    printf("compiler=%s\nflags=%s\ntimer_resolution_ns=%ld\n",
#ifdef __VERSION__
           __VERSION__,
#else
           "unknown",
#endif
           BUILD_FLAGS, resolution.tv_nsec);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--info")) return info();
    size_t front = argc == 4 ? strtoul(argv[2], NULL, 10) : 0;
    size_t execute = argc == 4 ? strtoul(argv[3], NULL, 10) : 0;
    if (!front || !execute) {
        fprintf(stderr, "Usage: bench FILE FRONT EXECUTE | bench --info\n");
        return 2;
    }

    Source source;
    Diagnostic error = {0};
    Measurement m = {0};
    TokenList *tokens = calloc(front, sizeof *tokens);
    Ast *asts = calloc(front, sizeof *asts);
    FILE *out = tmpfile(); // program output, kept apart from the CSV row
    bool ready = tokens && asts && out;
    bool ok = source_read(argv[1], &source, &error) && ready;
    // The first round warms caches and the allocator. Only the second one counts.
    for (int round = 0; ok && round < 2; round++)
        ok = measure(&source, tokens, asts, front, execute, out, &m, &error);

    if (ok) {
        printf("%zu,%zu,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%zu,%zu,%" PRIu64 ",%zu\n",
               front, execute, m.lex, m.parse, m.execute, m.tokens, m.nodes, m.steps,
               source.length);
    } else {
        fprintf(stderr, "bench: %s\n", ready ? error.message : "cannot allocate storage for the repetitions.");
    }
    if (out) fclose(out);
    free(tokens);
    free(asts);
    source_free(&source);
    return ok ? 0 : 1;
}
