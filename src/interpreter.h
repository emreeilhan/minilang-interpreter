#ifndef ML_INTERPRETER_H
#define ML_INTERPRETER_H

#include "ast.h"
#include <stdint.h>

#ifndef DEFAULT_MAX_STEPS
#define DEFAULT_MAX_STEPS 10000000u
#endif

// Maximum depth of nested blocks and expression nodes on the executed path.
// It bounds recursion, so a deep tree fails cleanly instead of overflowing
// the C stack. A chain such as 1 + 1 + 1 adds one level per operator.
#ifndef DEPTH_LIMIT
#define DEPTH_LIMIT 1000u
#endif

// Execute a complete AST and write program output to out. The AST must stay
// alive during the call. steps receives the number of charged steps, also on
// failure. On false, error holds the first runtime or resource-limit error.
bool interpret(const Ast *ast, FILE *out, uint64_t max_steps,
               uint64_t *steps, Diagnostic *error);

// Whole numbers below 1e21 print without a decimal point or exponent. Other
// values print with up to 15 significant digits. Negative zero prints as 0.
void number_print(FILE *out, double value);

#endif
