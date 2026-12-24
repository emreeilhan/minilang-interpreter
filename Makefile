CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
LDLIBS += -lm
FRONTEND = src/parser.c src/ast.c src/diagnostic.c src/source.c src/token.c src/lexer.c
RUNTIME = src/environment.c src/interpreter.c
HEADERS = $(wildcard src/*.h)
HOOKS = tests/alloc_hooks.h tests/alloc_hooks.c
TESTS = build/test_parser build/test_frontend build/test_ast build/test_memory build/test_runtime

RUNS = 10
OUT = build/experiments

.PHONY: all test bench results clean
all: minilang

minilang: src/main.c $(FRONTEND) $(RUNTIME) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

build/test_%: tests/%.c $(FRONTEND) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

# These probes replace malloc, realloc and free in project code.
build/test_runtime: $(RUNTIME)
build/test_memory build/test_runtime: build/test_%: tests/%.c $(FRONTEND) $(HEADERS) $(HOOKS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) -include tests/alloc_hooks.h $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

build/bench: tools/bench.c $(FRONTEND) $(RUNTIME) $(HEADERS)
	mkdir -p build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) '-DBUILD_FLAGS="$(strip $(CPPFLAGS) $(CFLAGS))"' $(filter %.c,$^) $(LDFLAGS) -o $@ $(LDLIBS)

# For example: make bench RUNS=10 OUT=experiments/results
# Only trials under build/ may replace earlier results.
bench: minilang build/bench
	python3 -B experiments/run.py --runs $(RUNS) --out $(OUT) $(if $(filter build/%,$(OUT)),--overwrite)

# Tables and charts from recorded data. This never changes raw.csv.
results:
	python3 -B experiments/analyze.py $(OUT)

test: minilang $(TESTS) build/bench
	python3 -B tests/frontend.py
	python3 -B experiments/run.py --runs 1 --out build/experiments-check --overwrite
	python3 -B tests/benchmark.py
	python3 -B tests/analysis.py
	python3 -B tests/runtime.py
	python3 -B tests/examples.py

clean:
	rm -f minilang $(TESTS) build/bench
