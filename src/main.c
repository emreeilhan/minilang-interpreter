// Ask for isatty and fileno, which C11 alone does not declare.
#if defined(__unix__) || defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#define HAS_TERMINAL_CHECK 1
#endif

#include "interpreter.h"
#include "lexer.h"
#include "parser.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef enum { MODE_RUN, MODE_TOKENS, MODE_AST, MODE_CHECK, MODE_HELP } Mode;

typedef struct {
    Mode mode;
    uint64_t max_steps;
    const char *path;
} Options;

static void usage(void) {
    printf("Usage: minilang [option] program.ml\n"
           "\n"
           "Run a program:\n"
           "  minilang program.ml       Parse and execute the program\n"
           "  --max-steps N             Stop after N execution steps (default %u)\n"
           "\n"
           "Inspect a program without running it:\n"
           "  --check                   Report lexical and syntax errors only\n"
           "  --tokens                  Display the tokens\n"
           "  --ast                     Display the abstract syntax tree\n"
           "\n"
           "Other:\n"
           "  --help                    Display this help\n"
           "  --                        End of options, for a file name that starts with -\n"
           "\n"
           "Examples, from the repository root:\n"
           "  ./minilang examples/factorial.ml\n"
           "  ./minilang --max-steps 1000 examples/errors/resource_limit.ml\n",
           (unsigned)DEFAULT_MAX_STEPS);
}

static bool usage_error(const char *problem, const char *arg) {
    fprintf(stderr, "minilang: %s", problem);
    if (arg) fprintf(stderr, " '%s'", arg);
    fputs(".\nTry 'minilang --help' for usage.\n", stderr);
    return false;
}

// Color only helps a person reading a terminal. NO_COLOR and TERM=dumb opt out.
static bool use_color(void) {
#ifdef HAS_TERMINAL_CHECK
    const char *no_color = getenv("NO_COLOR"), *term = getenv("TERM");
    return isatty(fileno(stderr)) && !(no_color && *no_color) && term && strcmp(term, "dumb");
#else
    return false;
#endif
}

static bool parse_steps(const char *text, uint64_t *steps) {
    // strtoull alone would also accept a sign, leading spaces and a suffix.
    if (!*text || text[strspn(text, "0123456789")]) return false;
    errno = 0;
    unsigned long long value = strtoull(text, NULL, 10);
    if (errno == ERANGE || value == 0) return false;
    *steps = value;
    return true;
}

static bool parse_options(int argc, char **argv, Options *options) {
    static const struct { const char *name; Mode mode; } modes[] = {
        {"--tokens", MODE_TOKENS}, {"--ast", MODE_AST},
        {"--check", MODE_CHECK}, {"--help", MODE_HELP}
    };
    *options = (Options){MODE_RUN, DEFAULT_MAX_STEPS, NULL};
    bool has_limit = false, only_files = false;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!only_files && !strcmp(arg, "--")) {
            only_files = true; // the usual way to pass a name that starts with '-'
        } else if (!only_files && !strcmp(arg, "--max-steps")) {
            if (++i == argc) return usage_error("missing step count after", arg);
            if (!parse_steps(argv[i], &options->max_steps))
                return usage_error("the step limit must be a whole number above 0, not", argv[i]);
            has_limit = true;
        } else if (!only_files && arg[0] == '-') {
            size_t m = 0, count = sizeof modes / sizeof *modes;
            while (m < count && strcmp(arg, modes[m].name)) m++;
            if (m == count) return usage_error("unknown option", arg);
            if (options->mode != MODE_RUN) return usage_error("only one mode is allowed, remove", arg);
            options->mode = modes[m].mode;
        } else {
            if (options->path) return usage_error("only one source file is allowed, remove", arg);
            options->path = arg;
        }
    }
    if (options->mode == MODE_HELP) return true;
    if (has_limit && options->mode != MODE_RUN)
        return usage_error("this mode does not run the program, remove", "--max-steps");
    if (!options->path) return usage_error("missing source file", NULL);
    return true;
}

// Takes ownership of tokens and releases them as soon as parsing ends.
static bool run_tree(const Options *options, const Source *source,
                     TokenList *tokens, Diagnostic *error) {
    Ast ast = {0};
    bool ok = parse(source, tokens, &ast, error);
    tokens_free(tokens);
    if (!ok) return false;
    if (options->mode == MODE_AST) {
        ast_print(stdout, &ast);
    } else if (options->mode == MODE_RUN) {
        uint64_t steps;
        ok = interpret(&ast, stdout, options->max_steps, &steps, error);
    }
    ast_free(&ast);
    return ok;
}

static bool run_source(const Options *options, const Source *source, Diagnostic *error) {
    TokenList tokens;
    if (!lex(source, &tokens, error)) return false;
    if (options->mode != MODE_TOKENS) return run_tree(options, source, &tokens, error);
    tokens_print(stdout, source, &tokens);
    tokens_free(&tokens);
    return true;
}

int main(int argc, char **argv) {
    Options options;
    if (!parse_options(argc, argv, &options)) return 1;

    bool ok = true;
    if (options.mode == MODE_HELP) {
        usage();
    } else {
        Source source;
        Diagnostic error;
        ok = source_read(options.path, &source, &error) &&
             run_source(&options, &source, &error);
        if (!ok) {
            fflush(stdout); // keep program output ahead of the diagnostic
            diagnostic_print(stderr, options.path, &error, source.data, source.length,
                             use_color());
        }
        source_free(&source);
    }
    if (fflush(stdout) || ferror(stdout)) {
        fprintf(stderr, "minilang: could not write output.\n");
        return 1;
    }
    return ok ? 0 : 1;
}
