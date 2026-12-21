CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
FRONTEND = src/diagnostic.c src/source.c src/token.c src/lexer.c
HEADERS = src/diagnostic.h src/source.h src/token.h src/lexer.h

.PHONY: all test clean
all: minilang

minilang: tools/tokens.c $(FRONTEND) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_frontend: tests/frontend.c $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

test: minilang build/test_frontend
	python3 tests/frontend.py

clean:
	rm -f minilang build/test_frontend
