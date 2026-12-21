#include "environment.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

size_t env_enter(Environment *env) {
    size_t outer_start = env->scope_start;
    env->scope_start = env->count;
    return outer_start;
}

void env_leave(Environment *env, size_t outer_start) {
    env->count = env->scope_start;
    env->scope_start = outer_start;
}

// Search backward from the newest binding down to index first.
static Binding *find_from(const Environment *env, const char *name, size_t first) {
    for (size_t i = env->count; i > first; i--) {
        if (!strcmp(env->items[i - 1].name, name)) return &env->items[i - 1];
    }
    return NULL;
}

Binding *env_find(const Environment *env, const char *name) {
    return find_from(env, name, 0);
}

bool env_in_current_scope(const Environment *env, const char *name) {
    return find_from(env, name, env->scope_start) != NULL;
}

bool env_declare(Environment *env, const char *name, double value) {
    if (env->count == env->capacity) {
        if (env->capacity > SIZE_MAX / sizeof *env->items / 2) return false;
        size_t capacity = env->capacity ? env->capacity * 2 : 16;
        Binding *items = realloc(env->items, capacity * sizeof *items);
        if (!items) return false;
        env->items = items;
        env->capacity = capacity;
    }
    env->items[env->count++] = (Binding){name, value};
    return true;
}

void env_free(Environment *env) {
    free(env->items);
    *env = (Environment){0};
}
