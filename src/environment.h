#ifndef ML_ENVIRONMENT_H
#define ML_ENVIRONMENT_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char *name; // borrowed from the AST
    double value;
} Binding;

// All live bindings share one stack. A scope is the slice that starts at
// scope_start, so leaving a scope only lowers count.
typedef struct {
    Binding *items;
    size_t count, capacity, scope_start;
} Environment;

// Start with Environment env = {0}, which is the empty global scope.
// Pass the value returned by env_enter to the matching env_leave.
size_t env_enter(Environment *env);
void env_leave(Environment *env, size_t outer_start);

// Nearest binding from the innermost scope outward, or NULL. The pointer is
// valid until the next env_declare.
Binding *env_find(const Environment *env, const char *name);
bool env_in_current_scope(const Environment *env, const char *name);

// Check env_in_current_scope first. Returns false if storage cannot grow.
bool env_declare(Environment *env, const char *name, double value);
void env_free(Environment *env);

#endif
