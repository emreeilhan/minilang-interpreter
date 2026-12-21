CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
LDLIBS += -lm
FRONTEND = src/parser.c src/ast.c src/diagnostic.c src/source.c src/token.c src/lexer.c
RUNTIME = src/environment.c src/interpreter.c
# Remove this placeholder when src/ast.c implements ast_print.
AST_PRINT = tools/ast_print_stub.c
HEADERS = $(wildcard src/*.h)
HOOKS = tests/alloc_hooks.h tests/alloc_hooks.c
TESTS = build/test_parser build/test_frontend build/test_ast build/test_memory build/test_runtime

.PHONY: all test clean
all: minilang

minilang: src/main.c $(FRONTEND) $(AST_PRINT) $(RUNTIME) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

build/test_%: tests/%.c $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

# These probes replace malloc, realloc and free in project code.
build/test_runtime: $(RUNTIME)
build/test_memory build/test_runtime: build/test_%: tests/%.c $(FRONTEND) $(HEADERS) $(HOOKS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) -include tests/alloc_hooks.h $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

test: minilang $(TESTS)
	python3 -B tests/frontend.py
	python3 -B tests/runtime.py

clean:
	rm -f minilang $(TESTS)
