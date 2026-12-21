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

static void usage(FILE *stream) {
    fprintf(stream,
            "Usage: minilang [option] program.ml\n"
            "\n"
            "  minilang program.ml                  Parse and execute the program\n"
            "  minilang --tokens program.ml         Display the tokens\n"
            "  minilang --ast program.ml            Display the abstract syntax tree\n"
            "  minilang --check program.ml          Check lexical and syntactic validity\n"
            "  minilang --max-steps N program.ml    Execute at most N steps (default %u)\n"
            "  minilang --help                      Display this help\n",
            (unsigned)DEFAULT_MAX_STEPS);
}

static bool usage_error(const char *message, const char *detail) {
    fprintf(stderr, "minilang: %s%s\n\n", message, detail);
    usage(stderr);
    return false;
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
    bool has_limit = false;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--max-steps")) {
            if (++i == argc) return usage_error("--max-steps needs a number", "");
            if (!parse_steps(argv[i], &options->max_steps))
                return usage_error("invalid step limit: ", argv[i]);
            has_limit = true;
        } else if (!strncmp(arg, "--", 2)) {
            size_t m = 0, count = sizeof modes / sizeof *modes;
            while (m < count && strcmp(arg, modes[m].name)) m++;
            if (m == count) return usage_error("unknown option: ", arg);
            if (options->mode != MODE_RUN) return usage_error("choose a single mode", "");
            options->mode = modes[m].mode;
        } else {
            if (options->path) return usage_error("more than one source file: ", arg);
            options->path = arg;
        }
    }
    if (options->mode == MODE_HELP) return true;
    if (has_limit && options->mode != MODE_RUN)
        return usage_error("--max-steps applies only when executing", "");
    if (!options->path) return usage_error("no source file", "");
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
        usage(stdout);
    } else {
        Source source;
        Diagnostic error;
        ok = source_read(options.path, &source, &error) &&
             run_source(&options, &source, &error);
        if (!ok) {
            fflush(stdout); // keep program output ahead of the diagnostic
            diagnostic_print(stderr, options.path, &error, source.data, source.length);
        }
        source_free(&source);
    }
    if (fflush(stdout) || ferror(stdout)) {
        fprintf(stderr, "minilang: could not write output.\n");
        return 1;
    }
    return ok ? 0 : 1;
}
