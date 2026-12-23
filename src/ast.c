#include "ast.h"
#include <float.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Track allocations independently of tree edges so unfinished nodes are owned too.
struct AstAllocation {
    // Padding keeps the following payload aligned for every AST node type.
    _Alignas(max_align_t) struct AstAllocation *next;
};

static void *allocate(Ast *ast, size_t size, SourceSpan span, Diagnostic *error) {
    struct AstAllocation *entry = NULL;
    if (size <= SIZE_MAX - sizeof *entry)
        entry = malloc(sizeof *entry + size);
    if (!entry) {
        *error = (Diagnostic){RESOURCE_ERROR, span, "cannot allocate AST storage."};
        return NULL;
    }
    entry->next = ast->allocations;
    ast->allocations = entry;
    // One malloc holds [header][payload]. Pointer arithmetic skips the
    // entire header including padding. Only the header is passed to free.
    return entry + 1;
}

Expr *ast_expr(Ast *ast, ExprKind kind, SourceSpan span, Diagnostic *error) {
    Expr *expr = allocate(ast, sizeof *expr, span, error);
    if (!expr) return NULL;
    *expr = (Expr){.kind = kind, .span = span};
    ast->node_count++;
    return expr;
}

Stmt *ast_stmt(Ast *ast, StmtKind kind, SourceSpan span, Diagnostic *error) {
    Stmt *stmt = allocate(ast, sizeof *stmt, span, error);
    if (!stmt) return NULL;
    *stmt = (Stmt){.kind = kind, .span = span};
    if (kind == STMT_BLOCK) stmt->block = (StmtList){0};
    if (kind == STMT_PRINT) stmt->print = (PrintList){0};
    if (kind == STMT_IF) stmt->branch.else_block = NULL;
    ast->node_count++;
    return stmt;
}

PrintItem *ast_print_item(Ast *ast, PrintKind kind, SourceSpan span, Diagnostic *error) {
    PrintItem *item = allocate(ast, sizeof *item, span, error);
    if (!item) return NULL;
    *item = (PrintItem){.kind = kind, .span = span};
    ast->node_count++;
    return item;
}

const char *ast_copy(Ast *ast, const char *bytes, size_t length,
                     SourceSpan span, Diagnostic *error) {
    if (length == SIZE_MAX) {
        *error = (Diagnostic){RESOURCE_ERROR, span, "AST text too long."};
        return NULL;
    }
    char *copy = allocate(ast, length + 1, span, error);
    if (!copy) return NULL;
    if (length) memcpy(copy, bytes, length);
    copy[length] = '\0';
    return copy;
}

void ast_append_stmt(StmtList *list, Stmt *stmt) {
    if (list->last) list->last->next = stmt;
    else list->first = stmt;
    list->last = stmt;
}

void ast_append_item(PrintList *list, PrintItem *item) {
    if (list->last) list->last->next = item;
    else list->first = item;
    list->last = item;
}

void ast_free(Ast *ast) {
    while (ast->allocations) {
        struct AstAllocation *entry = ast->allocations;
        ast->allocations = entry->next;
        free(entry);
    }
    *ast = (Ast){0};
}

static void indent(FILE *stream, int depth) {
    fprintf(stream, "%*s", 2 * depth, "");
}

static void print_number(FILE *stream, double value) {
    // Add precision only when reading the shorter text would change the value.
    char text[DBL_DECIMAL_DIG + 16]; // extra room for sign, point and exponent
    for (int digits = DBL_DIG; digits < DBL_DECIMAL_DIG; digits++) {
        int n = snprintf(text, sizeof text, "%.*g", digits, value);
        if (n > 0 && (size_t)n < sizeof text && strtod(text, NULL) == value) {
            fprintf(stream, "Number %s\n", text);
            return;
        }
    }
    fprintf(stream, "Number %.*g\n", DBL_DECIMAL_DIG, value);
}

static void print_expr(FILE *stream, const Expr *expr, int depth) {
    indent(stream, depth);
    switch (expr->kind) {
        case EXPR_NUMBER:
            print_number(stream, expr->number);
            break;
        case EXPR_VARIABLE:
            fprintf(stream, "Variable %s\n", expr->variable.text);
            break;
        case EXPR_UNARY:
            fprintf(stream, "Unary %s\n", token_name(expr->unary.op.kind));
            print_expr(stream, expr->unary.operand, depth + 1);
            break;
        case EXPR_BINARY:
            fprintf(stream, "Binary %s\n", token_name(expr->binary.op.kind));
            print_expr(stream, expr->binary.left, depth + 1);
            print_expr(stream, expr->binary.right, depth + 1);
            break;
    }
}

// The AST holds decoded bytes. Escape them again to keep each item on one line.
static void print_string(FILE *stream, const PrintItem *item, int depth) {
    indent(stream, depth);
    fputs("String \"", stream);
    for (size_t i = 0; i < item->string.length; i++) {
        unsigned char c = (unsigned char)item->string.data[i];
        switch (c) {
            case '\n': fputs("\\n", stream); break;
            case '\t': fputs("\\t", stream); break;
            case '"':  fputs("\\\"", stream); break;
            case '\\': fputs("\\\\", stream); break;
            default:
                if (c < 32 || c == 127) fprintf(stream, "\\x%02X", (unsigned)c);
                else fputc(c, stream);
        }
    }
    fputs("\"\n", stream);
}

static void print_list(FILE *stream, const StmtList *list, int depth);

static void print_block(FILE *stream, const Stmt *block, int depth, const char *label) {
    indent(stream, depth);
    fprintf(stream, "%s\n", label);
    print_list(stream, &block->block, depth + 1);
}

// Only nesting needs recursion. Siblings share the same depth and stack frame.
static void print_list(FILE *stream, const StmtList *list, int depth) {
    for (const Stmt *stmt = list->first; stmt; stmt = stmt->next) {
        indent(stream, depth);
        switch (stmt->kind) {
            case STMT_LET:
            case STMT_ASSIGN:
                fprintf(stream, "%s %s\n", stmt->kind == STMT_LET ? "Declaration" : "Assignment",
                        stmt->binding.name.text);
                print_expr(stream, stmt->binding.value, depth + 1);
                break;
            case STMT_PRINT:
                fputs("Print\n", stream);
                for (const PrintItem *item = stmt->print.first; item; item = item->next) {
                    if (item->kind == PRINT_EXPR) print_expr(stream, item->expr, depth + 1);
                    else print_string(stream, item, depth + 1);
                }
                break;
            case STMT_IF:
                fputs("If\n", stream);
                print_expr(stream, stmt->branch.condition, depth + 1);
                print_block(stream, stmt->branch.then_block, depth + 1, "Then Block");
                if (stmt->branch.else_block)
                    print_block(stream, stmt->branch.else_block, depth + 1, "Else Block");
                break;
            case STMT_WHILE:
                fputs("While\n", stream);
                print_expr(stream, stmt->loop.condition, depth + 1);
                print_block(stream, stmt->loop.body, depth + 1, "Block");
                break;
            case STMT_BLOCK:
                fputs("Block\n", stream);
                print_list(stream, &stmt->block, depth + 1);
                break;
        }
    }
}

void ast_print(FILE *stream, const Ast *ast) {
    fputs("Program\n", stream);
    print_list(stream, &ast->program, 1);
}
