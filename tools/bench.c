// Time the interpreter stages for one source file.
//
//   bench FILE FRONT EXECUTE   print one CSV row (see COLUMNS in experiments/run.py)
//   bench --info               print the compiler, its flags and the timer resolution
//
// FRONT is the number of times the source is scanned and parsed inside one timed
// interval, EXECUTE the number of times its tree is executed. Repeating short stages
// keeps them well above the timer resolution. Both must be from 1 to MAX_REPEATS.
// Reading the file, freeing the finished token lists and trees, and writing the CSV
// row are never timed. experiments/README.md lists the cleanup that is timed.
#define _POSIX_C_SOURCE 200809L
#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_REPEATS 1000000u

#ifndef BUILD_FLAGS
#define BUILD_FLAGS "unknown"
#endif

typedef struct {
    uint64_t lex, parse, execute; // nanoseconds for all repetitions
    uint64_t steps;               // per program, like the two counts below
    size_t tokens, nodes;
} Measurement;

static bool read_clock(uint64_t *ns, Diagnostic *error) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) {
        snprintf(error->message, sizeof error->message, "could not read the monotonic clock.");
        return false;
    }
    *ns = (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
    return true;
}

// tokens and asts hold front empty slots. Every result stays alive until its
// stage has been timed, so no free call falls inside an interval.
static bool measure(const Source *source, TokenList *tokens, Ast *asts, size_t front,
                    size_t execute, FILE *out, Measurement *m, Diagnostic *error) {
    uint64_t start = 0, end = 0;
    bool ok = read_clock(&start, error);
    for (size_t i = 0; ok && i < front; i++) ok = lex(source, &tokens[i], error);
    ok = ok && read_clock(&end, error);
    m->lex = end - start;

    ok = ok && read_clock(&start, error);
    for (size_t i = 0; ok && i < front; i++) ok = parse(source, &tokens[i], &asts[i], error);
    ok = ok && read_clock(&end, error);
    m->parse = end - start;

    ok = ok && read_clock(&start, error);
    for (size_t i = 0; ok && i < execute; i++)
        ok = interpret(&asts[0], out, DEFAULT_MAX_STEPS, &m->steps, error);
    ok = ok && read_clock(&end, error);
    m->execute = end - start;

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
    if (clock_getres(CLOCK_MONOTONIC, &resolution)) {
        fprintf(stderr, "bench: could not read the timer resolution.\n");
        return 1;
    }
    printf("compiler=%s\nflags=%s\ntimer_resolution_ns=%lld\n",
#ifdef __VERSION__
           __VERSION__,
#else
           "unknown",
#endif
           BUILD_FLAGS,
           (long long)resolution.tv_sec * 1000000000 + resolution.tv_nsec);
    return 0;
}

// strtoul alone would turn "-5" into a huge count and ignore a suffix.
static bool parse_repeats(const char *text, size_t *repeats) {
    if (!*text || text[strspn(text, "0123456789")]) return false;
    errno = 0;
    unsigned long value = strtoul(text, NULL, 10);
    if (errno == ERANGE || value == 0 || value > MAX_REPEATS) return false;
    *repeats = value;
    return true;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--info")) return info();
    if (argc != 4) {
        fprintf(stderr, "Usage: bench FILE FRONT EXECUTE | bench --info\n");
        return 2;
    }
    size_t front, execute;
    if (!parse_repeats(argv[2], &front) || !parse_repeats(argv[3], &execute)) {
        fprintf(stderr, "bench: FRONT and EXECUTE must be whole numbers from 1 to %u.\n",
                MAX_REPEATS);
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
