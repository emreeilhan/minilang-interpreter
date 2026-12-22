#include "ast.h"
#include "lexer.h"
#include <stdint.h>
#include <string.h>

// These tests construct trees directly. They do not exercise a parser.
static Diagnostic error;
static SourceSpan pos = {0, 1, 1, 1};

static bool build_print(Ast *ast, Source *source) {
    TokenList list;
    if (!lex(source, &list, &error)) return false;
    bool ok = false;
    if (list.count != 8 || list.items[2].kind != TOK_IDENTIFIER ||
        list.items[4].kind != TOK_STRING) goto done;
    Token name = list.items[2], text = list.items[4];
    Expr *ref = ast_expr(ast, EXPR_VARIABLE, name.span, &error);
    PrintItem *a = ast_print_item(ast, PRINT_EXPR, name.span, &error);
    PrintItem *b = ast_print_item(ast, PRINT_STRING, text.span, &error);
    Stmt *print = ast_stmt(ast, STMT_PRINT, (SourceSpan){0, source->length, 1, 1}, &error);
    if (!ref || !a || !b || !print) goto done;
    ref->variable.span = name.span;
    ref->variable.text = ast_copy(ast, source->data + name.span.offset,
                                  name.span.length, name.span, &error);
    a->expr = ref;
    b->string.length = text.string.length;
    b->string.data = ast_copy(ast, text.string.data, text.string.length, text.span, &error);
    if (!ref->variable.text || !b->string.data) goto done;
    ast_append_item(&print->print, a);
    ast_append_item(&print->print, b);
    ast_append_stmt(&ast->program, print);
    ok = true;
done:
    tokens_free(&list);
    return ok;
}

static bool ownership(Ast *ast, const char *path) {
    Source source;
    if (!source_read(path, &source, &error)) return false;
    bool ok = build_print(ast, &source);
    source_free(&source);
    if (!ok || !ast->program.first) return false;
    PrintList items = ast->program.first->print;
    PrintItem *a = items.first, *b = items.last;
    return a && b && a->next == b && a->kind == PRINT_EXPR && b->kind == PRINT_STRING &&
           !b->next && !strcmp(a->expr->variable.text, "score") &&
           b->string.length == 3 && !strcmp(b->string.data, "ok\n") &&
           ast->node_count == 4;
}

static bool display(Ast *ast, const char *path) {
    if (!ownership(ast, path)) return false;
    FILE *out = tmpfile();
    if (!out) return false;
    ast_print(out, ast);
    ast_print(out, ast);
    rewind(out);
    const char expected[] = "Program\n  Print\n    Variable score\n    String \"ok\\n\"\n";
    char actual[sizeof expected - 1];
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        if (fread(actual, 1, sizeof actual, out) != sizeof actual ||
            memcmp(actual, expected, sizeof actual) != 0) ok = false;
    }
    ok = ok && fgetc(out) == EOF && !ferror(out);
    fclose(out);
    return ok;
}

static bool expressions(Ast *ast) {
    Expr *left = ast_expr(ast, EXPR_NUMBER, pos, &error);
    Expr *right = ast_expr(ast, EXPR_NUMBER, (SourceSpan){3,1,1,4}, &error);
    Expr *neg = ast_expr(ast, EXPR_UNARY, (SourceSpan){2,2,1,3}, &error);
    Expr *sum = ast_expr(ast, EXPR_BINARY, (SourceSpan){0,4,1,1}, &error);
    if (!left || !right || !neg || !sum) return false;
    left->number = 2;
    right->number = 3;
    neg->unary.op = (Operator){TOK_MINUS, {2,1,1,3}};
    neg->unary.operand = right;
    sum->binary.op = (Operator){TOK_PLUS, {1,1,1,2}};
    sum->binary.left = left;
    sum->binary.right = neg;
    return sum->binary.op.span.column == 2 && sum->binary.left->number == 2 &&
           sum->binary.right->unary.op.span.column == 3 &&
           sum->binary.right->unary.operand->number == 3;
}

static bool statements(Ast *ast) {
    Stmt *decl = ast_stmt(ast, STMT_LET, pos, &error);
    Stmt *assign = ast_stmt(ast, STMT_ASSIGN, pos, &error);
    Stmt *branch = ast_stmt(ast, STMT_IF, pos, &error);
    Stmt *loop = ast_stmt(ast, STMT_WHILE, pos, &error);
    Stmt *body = ast_stmt(ast, STMT_BLOCK, pos, &error);
    Stmt *inner = ast_stmt(ast, STMT_BLOCK, pos, &error);
    if (!decl || !assign || !branch || !loop || !body || !inner) return false;
    ast_append_stmt(&ast->program, decl);
    ast_append_stmt(&ast->program, branch);
    branch->branch.then_block = body;
    ast_append_stmt(&body->block, loop);
    loop->loop.body = inner;
    ast_append_stmt(&inner->block, assign);
    return ast->program.first == decl && decl->next == branch &&
           ast->program.last == branch && !branch->next && !branch->branch.else_block &&
           branch->branch.then_block->block.first == loop &&
           loop->loop.body->block.last == assign && ast->node_count == 6;
}

static bool partial(Ast *ast) {
    if (!ast_stmt(ast, STMT_BLOCK, pos, &error)) return false;
    return !ast_copy(ast, "", SIZE_MAX - 1, pos, &error) &&
           error.kind == RESOURCE_ERROR && error.span.line == 1 && ast->node_count == 1;
}

static bool deep(Ast *ast) {
    Expr *expr = ast_expr(ast, EXPR_NUMBER, pos, &error);
    if (!expr) return false;
    for (size_t i = 0; i < 100000; i++) {
        Expr *parent = ast_expr(ast, EXPR_UNARY, pos, &error);
        if (!parent) return false;
        parent->unary.op = (Operator){TOK_MINUS, pos};
        parent->unary.operand = expr;
        expr = parent;
    }
    return ast->node_count == 100001;
}

static bool same_span(SourceSpan a, SourceSpan b) {
    return a.offset == b.offset && a.length == b.length &&
           a.line == b.line && a.column == b.column;
}

static bool constructors(Ast *ast) {
    const ExprKind expressions[] = {EXPR_NUMBER, EXPR_VARIABLE, EXPR_UNARY, EXPR_BINARY};
    const StmtKind statements[] = {
        STMT_LET, STMT_ASSIGN, STMT_PRINT, STMT_IF, STMT_WHILE, STMT_BLOCK
    };
    const PrintKind items[] = {PRINT_EXPR, PRINT_STRING};
    SourceSpan span = {37, 5, 3, 9};
    for (size_t i = 0; i < sizeof expressions / sizeof *expressions; i++) {
        Expr *e = ast_expr(ast, expressions[i], span, &error);
        if (!e || e->kind != expressions[i] || !same_span(e->span, span)) return false;
    }
    for (size_t i = 0; i < sizeof statements / sizeof *statements; i++) {
        Stmt *s = ast_stmt(ast, statements[i], span, &error);
        if (!s || s->kind != statements[i] || !same_span(s->span, span) || s->next)
            return false;
    }
    for (size_t i = 0; i < sizeof items / sizeof *items; i++) {
        PrintItem *p = ast_print_item(ast, items[i], span, &error);
        if (!p || p->kind != items[i] || !same_span(p->span, span) || p->next)
            return false;
    }
    return ast->node_count == 12;
}

static bool bindings(Ast *ast, const Source *source, const Token *t) {
    // let x = 10;\nx = x + 5;
    Stmt *decl = ast_stmt(ast, STMT_LET, (SourceSpan){0,11,1,1}, &error);
    Stmt *set = ast_stmt(ast, STMT_ASSIGN, (SourceSpan){12,10,2,1}, &error);
    Expr *initial = ast_expr(ast, EXPR_NUMBER, t[3].span, &error);
    Expr *ref = ast_expr(ast, EXPR_VARIABLE, t[7].span, &error);
    Expr *five = ast_expr(ast, EXPR_NUMBER, t[9].span, &error);
    Expr *sum = ast_expr(ast, EXPR_BINARY, (SourceSpan){16,5,2,5}, &error);
    if (!decl || !set || !initial || !ref || !five || !sum) return false;
    Identifier *names[] = {&decl->binding.name, &set->binding.name, &ref->variable};
    const size_t indices[] = {1, 5, 7};
    for (size_t i = 0; i < 3; ++i) {
        SourceSpan span = t[indices[i]].span;
        names[i]->span = span;
        names[i]->text = ast_copy(ast, source->data + span.offset, span.length, span, &error);
        if (!names[i]->text || strcmp(names[i]->text, "x")) return false;
    }
    initial->number = t[3].number;
    five->number = t[9].number;
    decl->binding.value = initial;
    sum->binary.op = (Operator){t[8].kind, t[8].span};
    sum->binary.left = ref;
    sum->binary.right = five;
    set->binding.value = sum;
    ast_append_stmt(&ast->program, decl);
    ast_append_stmt(&ast->program, set);

    const Stmt *first = ast->program.first;
    if (first != decl || first->next != set || set->next || ast->node_count != 6)
        return false;
    const Expr *rhs = first->next->binding.value;
    return first->kind == STMT_LET && first->binding.value->number == 10 &&
           same_span(first->binding.name.span, (SourceSpan){4,1,1,5}) &&
           set->kind == STMT_ASSIGN && same_span(set->binding.name.span, (SourceSpan){12,1,2,1}) &&
           rhs->kind == EXPR_BINARY && rhs->binary.op.kind == TOK_PLUS &&
           same_span(rhs->binary.op.span, (SourceSpan){18,1,2,7}) &&
           rhs->binary.left->kind == EXPR_VARIABLE && rhs->binary.right->number == 5 &&
           same_span(rhs->binary.left->variable.span, (SourceSpan){16,1,2,5});
}

static bool blocks(Ast *ast) {
    // if (1) {} else { {} }
    Stmt *s = ast_stmt(ast, STMT_IF, (SourceSpan){0,21,1,1}, &error);
    Expr *one = ast_expr(ast, EXPR_NUMBER, (SourceSpan){4,1,1,5}, &error);
    Stmt *yes = ast_stmt(ast, STMT_BLOCK, (SourceSpan){7,2,1,8}, &error);
    Stmt *no = ast_stmt(ast, STMT_BLOCK, (SourceSpan){15,6,1,16}, &error);
    Stmt *inner = ast_stmt(ast, STMT_BLOCK, (SourceSpan){17,2,1,18}, &error);
    if (!s || !one || !yes || !no || !inner) return false;
    one->number = 1;
    s->branch.condition = one;
    s->branch.then_block = yes;
    ast_append_stmt(&ast->program, s);
    if (s->branch.else_block || yes->block.first || yes->block.last) return false;
    s->branch.else_block = no;
    if (no->kind != STMT_BLOCK || no->block.first || no->block.last) return false;
    ast_append_stmt(&no->block, inner);
    StmtList nested = ast->program.first->branch.else_block->block;
    return nested.first == inner && nested.last == inner && !inner->next &&
           !inner->block.first && !inner->block.last && !yes->block.first;
}

static bool arithmetic(Ast *ast, const Token *t) {
    // Hand-build print(2 + 3 * 4); using lexer payloads and operator positions.
    Stmt *print = ast_stmt(ast, STMT_PRINT, (SourceSpan){0,17,1,1}, &error);
    SourceSpan expr_span = {6,9,1,7};
    PrintItem *item = ast_print_item(ast, PRINT_EXPR, expr_span, &error);
    Expr *add = ast_expr(ast, EXPR_BINARY, expr_span, &error);
    Expr *mul = ast_expr(ast, EXPR_BINARY, (SourceSpan){10,5,1,11}, &error);
    if (!print || !item || !add || !mul) return false;
    Expr *numbers[3];
    for (size_t i = 0; i < 3; i++) {
        const Token *number = &t[2 + i * 2];
        if (number->kind != TOK_NUMBER) return false;
        numbers[i] = ast_expr(ast, EXPR_NUMBER, number->span, &error);
        if (!numbers[i]) return false;
        numbers[i]->number = number->number;
    }
    mul->binary.op = (Operator){t[5].kind, t[5].span};
    mul->binary.left = numbers[1];
    mul->binary.right = numbers[2];
    add->binary.op = (Operator){t[3].kind, t[3].span};
    add->binary.left = numbers[0];
    add->binary.right = mul;
    item->expr = add;
    ast_append_item(&print->print, item);
    ast_append_stmt(&ast->program, print);

    if (ast->program.first != print || print->print.first != item || item->next)
        return false;
    const Expr *root = ast->program.first->print.first->expr;
    const Expr *right = root->binary.right;
    return ast->node_count == 7 && root->binary.op.kind == TOK_PLUS &&
           root->binary.op.span.column == 9 && root->binary.left->number == 2 &&
           right->kind == EXPR_BINARY && right->binary.op.kind == TOK_STAR &&
           right->binary.op.span.column == 13 && right->binary.left->number == 3 &&
           right->binary.right->number == 4;
}

static bool fixture(Ast *ast, const char *path, bool binding_case) {
    Source source;
    if (!source_read(path, &source, &error)) return false;
    TokenList list;
    bool ok = lex(&source, &list, &error);
    if (ok && binding_case)
        ok = list.count == 12 && list.items[3].kind == TOK_NUMBER &&
             list.items[9].kind == TOK_NUMBER && bindings(ast, &source, list.items);
    else if (ok)
        ok = list.count == 10 && arithmetic(ast, list.items);
    tokens_free(&list);
    source_free(&source);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    Ast ast = {0};
    bool ok = false;
    if (!strcmp(argv[1], "ownership")) ok = ownership(&ast, argv[2]);
    else if (!strcmp(argv[1], "display")) ok = display(&ast, argv[2]);
    else if (!strcmp(argv[1], "expressions")) ok = expressions(&ast);
    else if (!strcmp(argv[1], "statements")) ok = statements(&ast);
    else if (!strcmp(argv[1], "partial")) ok = partial(&ast);
    else if (!strcmp(argv[1], "deep")) ok = deep(&ast);
    else if (!strcmp(argv[1], "constructors")) ok = constructors(&ast);
    else if (!strcmp(argv[1], "blocks")) ok = blocks(&ast);
    else if (!strcmp(argv[1], "bindings")) ok = fixture(&ast, argv[2], true);
    else if (!strcmp(argv[1], "arithmetic")) ok = fixture(&ast, argv[2], false);
    ast_free(&ast);
    if (!ok || ast.allocations || ast.program.first || ast.program.last || ast.node_count)
        return 1;
    ast_free(&ast);
    puts("verified and released");
    return 0;
}
