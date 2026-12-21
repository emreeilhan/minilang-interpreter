#include "interpreter.h"
#include "environment.h"
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>

typedef struct {
    Environment env;
    FILE *out;
    uint64_t steps, max_steps;
    size_t depth;
    Diagnostic *error;
} Interpreter;

static bool eval(Interpreter *in, const Expr *expr, double *result);
static bool execute(Interpreter *in, const Stmt *stmt);

static bool fail(Interpreter *in, ErrorKind kind, SourceSpan span, const char *format, ...) {
    *in->error = (Diagnostic){.kind = kind, .span = span};
    va_list args;
    va_start(args, format);
    vsnprintf(in->error->message, sizeof in->error->message, format, args);
    va_end(args);
    return false;
}

static bool charge_step(Interpreter *in, SourceSpan span) {
    if (in->steps == in->max_steps)
        return fail(in, RESOURCE_ERROR, span, "execution-step limit of %" PRIu64 " reached.",
                    in->max_steps);
    in->steps++;
    return true;
}

static bool enter_level(Interpreter *in, SourceSpan span) {
    if (in->depth == DEPTH_LIMIT)
        return fail(in, RESOURCE_ERROR, span, "nesting limit of %u exceeded.",
                    (unsigned)DEPTH_LIMIT);
    in->depth++;
    return true;
}

static bool undeclared(Interpreter *in, const Identifier *name) {
    return fail(in, RUNTIME_ERROR, name->span, "undeclared variable '%.200s'.", name->text);
}

static bool eval_unary(Interpreter *in, const Expr *expr, double *result) {
    double value;
    if (!eval(in, expr->unary.operand, &value)) return false;
    switch (expr->unary.op.kind) {
        case TOK_PLUS: *result = value; return true;
        case TOK_MINUS: *result = -value; return true;
        case TOK_NOT: *result = value == 0; return true;
        default: return fail(in, RUNTIME_ERROR, expr->unary.op.span, "invalid unary operator.");
    }
}

// Skip the right operand when the left one already decides the result.
static bool eval_logical(Interpreter *in, const Expr *expr, double *result) {
    double value;
    if (!eval(in, expr->binary.left, &value)) return false;
    bool decided = expr->binary.op.kind == TOK_AND ? value == 0 : value != 0;
    if (!decided && !eval(in, expr->binary.right, &value)) return false;
    *result = value != 0;
    return true;
}

static bool eval_binary(Interpreter *in, const Expr *expr, double *result) {
    Operator op = expr->binary.op;
    if (op.kind == TOK_AND || op.kind == TOK_OR) return eval_logical(in, expr, result);

    double a, b;
    if (!eval(in, expr->binary.left, &a) || !eval(in, expr->binary.right, &b)) return false;
    switch (op.kind) {
        case TOK_PLUS: *result = a + b; break;
        case TOK_MINUS: *result = a - b; break;
        case TOK_STAR: *result = a * b; break;
        case TOK_SLASH:
            if (b == 0) return fail(in, RUNTIME_ERROR, op.span, "division by zero.");
            *result = a / b;
            break;
        case TOK_LESS: *result = a < b; break;
        case TOK_LESS_EQUAL: *result = a <= b; break;
        case TOK_GREATER: *result = a > b; break;
        case TOK_GREATER_EQUAL: *result = a >= b; break;
        case TOK_EQUAL: *result = a == b; break;
        case TOK_NOT_EQUAL: *result = a != b; break;
        default: return fail(in, RUNTIME_ERROR, op.span, "invalid binary operator.");
    }
    if (!isfinite(*result))
        return fail(in, RUNTIME_ERROR, op.span, "result outside double range.");
    return true;
}

static bool eval_node(Interpreter *in, const Expr *expr, double *result) {
    switch (expr->kind) {
        case EXPR_NUMBER:
            *result = expr->number;
            return true;
        case EXPR_VARIABLE: {
            const Binding *binding = env_find(&in->env, expr->variable.text);
            if (!binding) return undeclared(in, &expr->variable);
            *result = binding->value;
            return true;
        }
        case EXPR_UNARY: return eval_unary(in, expr, result);
        case EXPR_BINARY: return eval_binary(in, expr, result);
    }
    return fail(in, RUNTIME_ERROR, expr->span, "invalid expression.");
}

static bool eval(Interpreter *in, const Expr *expr, double *result) {
    if (!enter_level(in, expr->span)) return false;
    bool ok = eval_node(in, expr, result);
    in->depth--;
    return ok;
}

static bool execute_list(Interpreter *in, const StmtList *list) {
    for (const Stmt *stmt = list->first; stmt; stmt = stmt->next) {
        if (!execute(in, stmt)) return false;
    }
    return true;
}

static bool execute_block(Interpreter *in, const Stmt *block) {
    if (!enter_level(in, block->span)) return false;
    size_t outer_start = env_enter(&in->env);
    bool ok = execute_list(in, &block->block);
    env_leave(&in->env, outer_start);
    in->depth--;
    return ok;
}

static bool declare(Interpreter *in, const Stmt *stmt) {
    const Identifier *name = &stmt->binding.name;
    double value;
    // The initializer still sees an outer variable with the same name.
    if (!eval(in, stmt->binding.value, &value)) return false;
    if (env_in_current_scope(&in->env, name->text))
        return fail(in, RUNTIME_ERROR, name->span,
                    "variable '%.200s' is already declared in this scope.", name->text);
    if (!env_declare(&in->env, name->text, value))
        return fail(in, RESOURCE_ERROR, name->span, "cannot allocate variable storage.");
    return true;
}

static bool assign(Interpreter *in, const Stmt *stmt) {
    double value;
    if (!eval(in, stmt->binding.value, &value)) return false;
    Binding *binding = env_find(&in->env, stmt->binding.name.text);
    if (!binding) return undeclared(in, &stmt->binding.name);
    binding->value = value;
    return true;
}

// Evaluate every item before writing, so a failing item leaves no partial line.
static bool print(Interpreter *in, const Stmt *stmt) {
    size_t count = 0;
    for (const PrintItem *item = stmt->print.first; item; item = item->next)
        if (item->kind == PRINT_EXPR) count++;

    double *values = NULL;
    if (count && !(values = malloc(count * sizeof *values)))
        return fail(in, RESOURCE_ERROR, stmt->span, "cannot allocate print values.");
    size_t i = 0;
    for (const PrintItem *item = stmt->print.first; item; item = item->next) {
        if (item->kind == PRINT_EXPR && !eval(in, item->expr, &values[i++])) {
            free(values);
            return false;
        }
    }

    i = 0;
    for (const PrintItem *item = stmt->print.first; item; item = item->next) {
        if (item != stmt->print.first) fputc(' ', in->out);
        if (item->kind == PRINT_EXPR) number_print(in->out, values[i++]);
        else fwrite(item->string.data, 1, item->string.length, in->out);
    }
    fputc('\n', in->out);
    free(values);
    return true;
}

static bool execute_if(Interpreter *in, const Stmt *stmt) {
    double condition;
    if (!eval(in, stmt->branch.condition, &condition)) return false;
    const Stmt *block = condition != 0 ? stmt->branch.then_block : stmt->branch.else_block;
    return !block || execute_block(in, block);
}

static bool execute_while(Interpreter *in, const Stmt *stmt) {
    const Expr *condition = stmt->loop.condition;
    for (;;) {
        double value;
        if (!charge_step(in, condition->span) || !eval(in, condition, &value)) return false;
        if (value == 0) return true;
        if (!execute_block(in, stmt->loop.body)) return false;
    }
}

static bool execute(Interpreter *in, const Stmt *stmt) {
    if (!charge_step(in, stmt->span)) return false;
    switch (stmt->kind) {
        case STMT_LET: return declare(in, stmt);
        case STMT_ASSIGN: return assign(in, stmt);
        case STMT_PRINT: return print(in, stmt);
        case STMT_IF: return execute_if(in, stmt);
        case STMT_WHILE: return execute_while(in, stmt);
        case STMT_BLOCK: return execute_block(in, stmt);
    }
    return fail(in, RUNTIME_ERROR, stmt->span, "invalid statement.");
}

bool interpret(const Ast *ast, FILE *out, uint64_t max_steps,
               uint64_t *steps, Diagnostic *error) {
    Interpreter in = {.out = out, .max_steps = max_steps, .error = error};
    bool ok = execute_list(&in, &ast->program);
    env_free(&in.env);
    *steps = in.steps;
    return ok;
}

void number_print(FILE *out, double value) {
    if (value == 0) fputc('0', out); // also hides the sign of negative zero
    else if (fabs(value) < 1e21 && value == floor(value)) fprintf(out, "%.0f", value);
    else fprintf(out, "%.15g", value);
}
