// The wrappers themselves must call the real allocator.
#undef malloc
#undef realloc
#undef free

size_t calls, fail_at, live;

void *test_malloc(size_t size) {
    if (++calls == fail_at) return NULL;
    void *ptr = malloc(size);
    if (ptr) live++;
    return ptr;
}

void *test_realloc(void *ptr, size_t size) {
    if (++calls == fail_at) return NULL;
    // A failed realloc leaves the existing allocation with its caller.
    int fresh = ptr == NULL;
    void *result = realloc(ptr, size);
    if (fresh && result) live++;
    return result;
}

void test_free(void *ptr) {
    if (ptr) live--;
    free(ptr);
}
