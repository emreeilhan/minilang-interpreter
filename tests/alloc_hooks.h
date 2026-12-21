// Force-included only when building the memory probe. Include stdlib first
// so the macros affect project calls, not the library declarations.
#include <stdlib.h>

void *test_malloc(size_t size);
void *test_realloc(void *ptr, size_t size);
void test_free(void *ptr);

#define malloc test_malloc
#define realloc test_realloc
#define free test_free
