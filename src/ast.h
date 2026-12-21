#ifndef ML_AST_H
#define ML_AST_H

#include "token.h"

typedef struct Expr Expr;
typedef struct Stmt Stmt;
typedef struct PrintItem PrintItem;

typedef struct {
    const char *text;
    SourceSpan span;
} Identifier;

typedef struct {
    TokenKind kind;
    SourceSpan span;
} Operator;

typedef enum { EXPR_NUMBER, EXPR_VARIABLE, EXPR_UNARY, EXPR_BINARY } ExprKind;
struct Expr {
    ExprKind kind;
    SourceSpan span;
    union {
        double number;
        Identifier variable;
        struct { Operator op; Expr *operand; } unary;
        struct { Operator op; Expr *left, *right; } binary;
    };
};

typedef enum { PRINT_EXPR, PRINT_STRING } PrintKind;
struct PrintItem {
    PrintKind kind;
    SourceSpan span;
    PrintItem *next;
    union {
        Expr *expr;
        struct { const char *data; size_t length; } string;
    };
};

typedef struct { Stmt *first, *last; } StmtList;
typedef struct { PrintItem *first, *last; } PrintList;

typedef enum {
    STMT_LET, STMT_ASSIGN, STMT_PRINT, STMT_IF, STMT_WHILE, STMT_BLOCK
} StmtKind;

struct Stmt {
    StmtKind kind;
    SourceSpan span;
    Stmt *next;
    union {
        struct { Identifier name; Expr *value; } binding; // let and assignment
        PrintList print;
        struct { Expr *condition; Stmt *then_block, *else_block; } branch;
        struct { Expr *condition; Stmt *body; } loop;
        StmtList block;
    };
};

typedef struct {
    StmtList program;
    size_t node_count; // expressions, statements and print items
    struct AstAllocation *allocations;
} Ast;

// Start with Ast ast = {0}. All returned pointers live until ast_free.
// On NULL, stop building and free the entire partial tree.
Expr *ast_expr(Ast *ast, ExprKind kind, SourceSpan span, Diagnostic *error);
Stmt *ast_stmt(Ast *ast, StmtKind kind, SourceSpan span, Diagnostic *error);
PrintItem *ast_print_item(Ast *ast, PrintKind kind, SourceSpan span, Diagnostic *error);
const char *ast_copy(Ast *ast, const char *bytes, size_t length,
                     SourceSpan span, Diagnostic *error);

// Append each fresh node to exactly one list.
void ast_append_stmt(StmtList *list, Stmt *stmt);
void ast_append_item(PrintList *list, PrintItem *item);
void ast_free(Ast *ast);

// Print the tree with indentation for --ast.
void ast_print(FILE *stream, const Ast *ast);

#endif
