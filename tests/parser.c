#include "lexer.h"
#include "parser.h"
#include <string.h>

// Compact prefix notation makes grouping and operand order observable in tests.
static void expression(const Expr *e) {
    switch (e->kind) {
        case EXPR_NUMBER: printf("%.17g", e->number); break;
        case EXPR_VARIABLE: fputs(e->variable.text, stdout); break;
        case EXPR_UNARY:
            printf("(%s ", token_name(e->unary.op.kind));
            expression(e->unary.operand);
            putchar(')');
            break;
        case EXPR_BINARY:
            printf("(%s ", token_name(e->binary.op.kind));
            expression(e->binary.left);
            putchar(' ');
            expression(e->binary.right);
            putchar(')');
            break;
    }
}

static void statement(const Stmt *s) {
    switch (s->kind) {
        case STMT_LET:
        case STMT_ASSIGN:
            printf("(%s %s ", s->kind == STMT_LET ? "let" : "set", s->binding.name.text);
            expression(s->binding.value);
            break;
        case STMT_PRINT:
            printf("(print");
            for (const PrintItem *i = s->print.first; i; i = i->next) {
                putchar(' ');
                if (i->kind == PRINT_EXPR) expression(i->expr);
                else printf("[%zu:%s]", i->string.length, i->string.data);
            }
            break;
        case STMT_IF:
            printf("(if ");
            expression(s->branch.condition);
            putchar(' ');
            statement(s->branch.then_block);
            if (s->branch.else_block) {
                putchar(' ');
                statement(s->branch.else_block);
            }
            break;
        case STMT_WHILE:
            printf("(while ");
            expression(s->loop.condition);
            putchar(' ');
            statement(s->loop.body);
            break;
        case STMT_BLOCK:
            printf("(block");
            for (const Stmt *child = s->block.first; child; child = child->next) {
                putchar(' ');
                statement(child);
            }
            break;
    }
    putchar(')');
}

static void span(SourceSpan s) {
    printf("%zu %zu %zu %zu\n", s.offset, s.length, s.line, s.column);
}

static bool inspect(const Ast *ast, const char *mode) {
    const Stmt *s = ast->program.first;
    if (!strcmp(mode, "count")) {
        printf("%zu\n", ast->node_count);
    } else if (!strcmp(mode, "unary-spans")) {
        if (!s || s->kind != STMT_ASSIGN) return false;
        const Expr *e = s->binding.value;
        while (e->kind == EXPR_UNARY) {
            span(e->unary.op.span);
            e = e->unary.operand;
        }
        span(e->span);
    } else if (!strcmp(mode, "locations")) {
        if (!s || s->kind != STMT_LET || s->binding.value->kind != EXPR_BINARY) return false;
        const Expr *e = s->binding.value;
        if (e->binary.left->kind != EXPR_VARIABLE) return false;
        span(s->span);
        span(s->binding.name.span);
        span(e->span);
        span(e->binary.left->span);
        span(e->binary.left->variable.span);
        span(e->binary.op.span);
        span(e->binary.right->span);
    } else if (!strcmp(mode, "tree")) {
        for (; s; s = s->next) {
            statement(s);
            putchar('\n');
        }
    } else return false;
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    Source source;
    TokenList tokens = {0};
    Ast ast = {0};
    Diagnostic error;
    bool ok = source_read(argv[2], &source, &error) &&
              lex(&source, &tokens, &error) && parse(&source, &tokens, &ast, &error);
    if (!ok) diagnostic_print(stderr, argv[2], &error, source.data, source.length, false);
    tokens_free(&tokens);
    source_free(&source);
    // No tree field may borrow token or source storage.
    if (ok) ok = inspect(&ast, argv[1]);
    ast_free(&ast);
    return ok ? 0 : 1;
}
