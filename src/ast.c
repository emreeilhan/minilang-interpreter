#include "ast.h"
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
