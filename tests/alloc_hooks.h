// Force-included only when building the allocation probes. Include stdlib first
// so the macros affect project calls, not the library declarations.
#include <stdlib.h>

// calls counts malloc and realloc. Call number fail_at fails, 0 disables this.
// live counts blocks that have not been freed.
extern size_t calls, fail_at, live;

void *test_malloc(size_t size);
void *test_realloc(void *ptr, size_t size);
void test_free(void *ptr);

#define malloc test_malloc
#define realloc test_realloc
#define free test_free
