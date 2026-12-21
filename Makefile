CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
FRONTEND = src/parser.c src/ast.c src/diagnostic.c src/source.c src/token.c src/lexer.c
HEADERS = src/parser.h src/ast.h src/diagnostic.h src/source.h src/token.h src/lexer.h

.PHONY: all test clean
all: minilang

minilang: tools/frontend.c $(FRONTEND) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_%: tests/%.c $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_memory: tests/memory.c tests/alloc_hooks.h $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) -include tests/alloc_hooks.h $(filter %.c,$^) $(LDFLAGS) -o $@

test: minilang build/test_parser build/test_frontend build/test_ast build/test_memory
	python3 -B tests/frontend.py

clean:
	rm -f minilang build/test_parser build/test_frontend build/test_ast build/test_memory
