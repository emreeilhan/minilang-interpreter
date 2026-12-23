// Execute trees written in a small prefix notation, so the runtime can be
// tested without a parser. The MiniLang lexer supplies tokens and positions.
//
//   statement: (let x expr)  (= x expr)  (print item ...)
//              (if expr block)  (if expr block block)  (while expr block)
//              block
//   block:     { statement ... }
//   expr:      number  name  (op expr)  (op expr expr)
#include "interpreter.h"
#include "lexer.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    const Source *source;
    const Token *next;
    Ast *ast;
    Diagnostic *error;
} Reader;

static bool take(Reader *r, TokenKind kind) {
    if (r->next->kind != kind) return false;
    r->next++;
    return true;
}

static bool reject(Reader *r, const char *message) {
    *r->error = (Diagnostic){.kind = SYNTAX_ERROR, .span = r->next->span};
    snprintf(r->error->message, sizeof r->error->message, "%s", message);
    return false;
}

// Extend a span through the last consumed token.
static void close_span(const Reader *r, SourceSpan *span) {
    SourceSpan last = r->next[-1].span;
    span->length = last.offset + last.length - span->offset;
}

static bool read_name(Reader *r, Identifier *name) {
    const Token *t = r->next;
    if (!take(r, TOK_IDENTIFIER)) return reject(r, "expected a name.");
    name->span = t->span;
    name->text = ast_copy(r->ast, r->source->data + t->span.offset, t->span.length,
                          t->span, r->error);
    return name->text != NULL;
}

static bool read_expr(Reader *r, Expr **out) {
    const Token *t = r->next;
    ExprKind kind = EXPR_UNARY; // corrected below when a second operand follows
    if (t->kind == TOK_NUMBER) kind = EXPR_NUMBER;
    else if (t->kind == TOK_IDENTIFIER) kind = EXPR_VARIABLE;
    else if (t->kind != TOK_LPAREN) return reject(r, "expected an expression.");

    Expr *expr = ast_expr(r->ast, kind, t->span, r->error);
    if (!expr) return false;
    *out = expr;
    if (kind == EXPR_VARIABLE) return read_name(r, &expr->variable);
    r->next++;
    if (kind == EXPR_NUMBER) {
        expr->number = t->number;
        return true;
    }

    Operator op = {r->next->kind, r->next->span};
    if (op.kind == TOK_EOF) return reject(r, "expected an operator.");
    r->next++;
    Expr *left, *right;
    if (!read_expr(r, &left)) return false;
    if (r->next->kind == TOK_RPAREN) {
        expr->unary.op = op;
        expr->unary.operand = left;
    } else {
        if (!read_expr(r, &right)) return false;
        expr->kind = EXPR_BINARY;
        expr->binary.op = op;
        expr->binary.left = left;
        expr->binary.right = right;
    }
    if (!take(r, TOK_RPAREN)) return reject(r, "expected ).");
    close_span(r, &expr->span);
    return true;
}

static bool read_print(Reader *r, PrintList *list) {
    do {
        const Token *t = r->next;
        PrintKind kind = t->kind == TOK_STRING ? PRINT_STRING : PRINT_EXPR;
        PrintItem *item = ast_print_item(r->ast, kind, t->span, r->error);
        if (!item) return false;
        if (kind == PRINT_STRING) {
            r->next++;
            item->string.length = t->string.length;
            item->string.data = ast_copy(r->ast, t->string.data, t->string.length,
                                         t->span, r->error);
            if (!item->string.data) return false;
        } else {
            if (!read_expr(r, &item->expr)) return false;
            item->span = item->expr->span;
        }
        ast_append_item(list, item);
    } while (r->next->kind != TOK_RPAREN);
    return true;
}

static bool read_stmt(Reader *r, Stmt **out);

static bool read_block(Reader *r, Stmt **out) {
    Stmt *block = ast_stmt(r->ast, STMT_BLOCK, r->next->span, r->error);
    if (!block) return false;
    if (!take(r, TOK_LBRACE)) return reject(r, "expected {.");
    while (!take(r, TOK_RBRACE)) {
        Stmt *stmt;
        if (!read_stmt(r, &stmt)) return false;
        ast_append_stmt(&block->block, stmt);
    }
    close_span(r, &block->span);
    *out = block;
    return true;
}

static bool read_stmt(Reader *r, Stmt **out) {
    if (r->next->kind == TOK_LBRACE) return read_block(r, out);
    SourceSpan span = r->next->span;
    if (!take(r, TOK_LPAREN)) return reject(r, "expected a statement.");
    StmtKind kind;
    switch (r->next->kind) {
        case TOK_LET: kind = STMT_LET; break;
        case TOK_ASSIGN: kind = STMT_ASSIGN; break;
        case TOK_PRINT: kind = STMT_PRINT; break;
        case TOK_IF: kind = STMT_IF; break;
        case TOK_WHILE: kind = STMT_WHILE; break;
        default: return reject(r, "expected a statement keyword.");
    }
    r->next++;
    Stmt *stmt = ast_stmt(r->ast, kind, span, r->error);
    if (!stmt) return false;

    bool ok;
    if (kind == STMT_PRINT) {
        ok = read_print(r, &stmt->print);
    } else if (kind == STMT_IF) {
        ok = read_expr(r, &stmt->branch.condition) && read_block(r, &stmt->branch.then_block) &&
             (r->next->kind == TOK_RPAREN || read_block(r, &stmt->branch.else_block));
    } else if (kind == STMT_WHILE) {
        ok = read_expr(r, &stmt->loop.condition) && read_block(r, &stmt->loop.body);
    } else {
        ok = read_name(r, &stmt->binding.name) && read_expr(r, &stmt->binding.value);
    }
    if (!ok) return false;
    if (!take(r, TOK_RPAREN)) return reject(r, "expected ).");
    close_span(r, &stmt->span);
    *out = stmt;
    return true;
}

static bool read_tree(const Source *source, Ast *ast, Diagnostic *error) {
    TokenList tokens;
    if (!lex(source, &tokens, error)) return false;
    Reader r = {source, tokens.items, ast, error};
    bool ok = true;
    while (ok && r.next->kind != TOK_EOF) {
        Stmt *stmt;
        ok = read_stmt(&r, &stmt);
        if (ok) ast_append_stmt(&ast->program, stmt);
    }
    tokens_free(&tokens);
    return ok;
}

// Fail each runtime allocation in turn. Output goes to a scratch file.
static bool check_allocations(const Ast *ast, uint64_t max_steps, size_t *points) {
    FILE *scratch = tmpfile();
    if (!scratch) return false;
    size_t before = live;
    bool ok = true;
    uint64_t steps;
    Diagnostic error;
    calls = fail_at = 0;
    ok = interpret(ast, scratch, max_steps, &steps, &error) && live == before;
    *points = calls;
    for (size_t i = 1; ok && i <= *points; i++) {
        calls = 0;
        fail_at = i;
        ok = !interpret(ast, scratch, max_steps, &steps, &error) &&
             error.kind == RESOURCE_ERROR && live == before && calls == i;
    }
    fail_at = 0;
    fclose(scratch);
    return ok;
}

// Usage: test_runtime run|steps|memory max_steps file
int main(int argc, char **argv) {
    if (argc != 4) return 2;
    const char *mode = argv[1], *path = argv[3];
    uint64_t max_steps = strtoull(argv[2], NULL, 10), steps = 0;
    Source source;
    Diagnostic error;
    Ast ast = {0};
    if (!source_read(path, &source, &error) || !read_tree(&source, &ast, &error)) {
        diagnostic_print(stderr, path, &error, source.data, source.length, false);
        ast_free(&ast);
        source_free(&source);
        return 2;
    }

    bool ok;
    if (!strcmp(mode, "memory")) {
        size_t points = 0;
        ok = check_allocations(&ast, max_steps, &points);
        printf("%zu\n", points);
    } else {
        ok = interpret(&ast, stdout, max_steps, &steps, &error);
        if (!strcmp(mode, "steps")) printf("%llu steps\n", (unsigned long long)steps);
        fflush(stdout);
        if (!ok) diagnostic_print(stderr, path, &error, source.data, source.length, false);
    }
    ast_free(&ast);
    source_free(&source);
    if (live) {
        fprintf(stderr, "%zu live blocks\n", live);
        return 3;
    }
    return ok ? 0 : 1;
}
