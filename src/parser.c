#include "parser.h"

typedef struct {
    const Source *source;
    const Token *current;
    Ast *ast;
    Diagnostic *error;
} Parser;

static SourceSpan through(SourceSpan first, SourceSpan last) {
    first.length = last.offset + last.length - first.offset;
    return first;
}

static void report(Parser *p, ErrorKind kind, const char *message) {
    *p->error = (Diagnostic){.kind = kind, .span = p->current->span};
    snprintf(p->error->message, sizeof p->error->message, "%s", message);
}

static bool accept(Parser *p, TokenKind kind) {
    if (p->current->kind != kind) return false;
    p->current++;
    return true;
}

static bool expect(Parser *p, TokenKind kind, const char *message) {
    if (accept(p, kind)) return true;
    report(p, SYNTAX_ERROR, message);
    return false;
}

static bool identifier(Parser *p, Identifier *name) {
    SourceSpan span = p->current->span;
    if (!expect(p, TOK_IDENTIFIER, "expected an identifier after 'let'.")) return false;
    name->span = span;
    name->text = ast_copy(p->ast, p->source->data + span.offset, span.length, span, p->error);
    return name->text != NULL;
}

// Larger numbers bind more tightly. Zero ends the current expression.
static unsigned precedence(TokenKind kind) {
    switch (kind) {
        case TOK_OR: return 1;
        case TOK_AND: return 2;
        case TOK_EQUAL: case TOK_NOT_EQUAL: return 3;
        case TOK_LESS: case TOK_LESS_EQUAL:
        case TOK_GREATER: case TOK_GREATER_EQUAL: return 4;
        case TOK_PLUS: case TOK_MINUS: return 5;
        case TOK_STAR: case TOK_SLASH: return 6;
        default: return 0;
    }
}

enum { LOWEST_PRECEDENCE = 1, UNARY_PRECEDENCE = 7 };

// minimum decides which binary operators belong to this call.
// budget counts levels still available on the way down. On return,
// height measures the deepest path built here, including grouping pairs.
// Leaves use zero levels. Each child of an operator gets one fewer level.

static Expr *expression(Parser *p, unsigned minimum, unsigned budget, unsigned *height);

static Expr *prefix(Parser *p, unsigned budget, unsigned *height) {
    const Token *start = p->current;
    *height = 0;
    if (accept(p, TOK_NUMBER)) {
        Expr *number = ast_expr(p->ast, EXPR_NUMBER, start->span, p->error);
        if (number) number->number = start->number;
        return number;
    }
    if (start->kind == TOK_IDENTIFIER) {
        Expr *ref = ast_expr(p->ast, EXPR_VARIABLE, start->span, p->error);
        if (!ref || !identifier(p, &ref->variable)) return NULL;
        return ref;
    }

    if (start->kind == TOK_STRING) {
        report(p, SYNTAX_ERROR, "a string is only valid as a direct print item.");
        return NULL;
    }
    bool group = start->kind == TOK_LPAREN;
    if (!group && start->kind != TOK_PLUS && start->kind != TOK_MINUS && start->kind != TOK_NOT) {
        report(p, SYNTAX_ERROR, "expected an expression.");
        return NULL;
    }
    if (!budget) {
        report(p, RESOURCE_ERROR, "expression nesting limit exceeded.");
        return NULL;
    }
    p->current++;
    Expr *child = expression(p, group ? LOWEST_PRECEDENCE : UNARY_PRECEDENCE, budget - 1, height);
    if (!child) return NULL;
    (*height)++;
    if (group) {
        if (!expect(p, TOK_RPAREN, "expected ')' after expression.")) return NULL;
        child->span = through(start->span, p->current[-1].span);
        return child;
    }

    Expr *node = ast_expr(p->ast, EXPR_UNARY, through(start->span, child->span), p->error);
    if (!node) return NULL;
    node->unary.op = (Operator){start->kind, start->span};
    node->unary.operand = child;
    return node;
}

static Expr *expression(Parser *p, unsigned minimum, unsigned budget, unsigned *height) {
    Expr *left = prefix(p, budget, height);
    if (!left) return NULL;
    while (precedence(p->current->kind) >= minimum) {
        // A long left-associative chain grows the tree even without recursion.
        if (*height >= budget) {
            report(p, RESOURCE_ERROR, "expression nesting limit exceeded.");
            return NULL;
        }
        const Token *op = p->current++;
        unsigned right_height;
        // Equal precedence stays in this loop, making binary operators left-associative.
        Expr *right = expression(p, precedence(op->kind) + 1, budget - 1, &right_height);
        if (!right) return NULL;
        SourceSpan span = through(left->span, right->span);
        Expr *node = ast_expr(p->ast, EXPR_BINARY, span, p->error);
        if (!node) return NULL;
        node->binary.op = (Operator){op->kind, op->span};
        node->binary.left = left;
        node->binary.right = right;
        // The next operator will wrap this entire subtree, including its RHS.
        *height = 1 + (*height > right_height ? *height : right_height);
        left = node;
    }
    if (p->current->kind == TOK_ASSIGN) {
        report(p, SYNTAX_ERROR, "assignment cannot be used as an expression.");
        return NULL;
    }
    return left;
}

static Expr *parse_expression(Parser *p) {
    unsigned height;
    return expression(p, LOWEST_PRECEDENCE, MAX_EXPR_DEPTH, &height);
}

static Stmt *statement(Parser *p, unsigned depth);

static Stmt *block(Parser *p, unsigned depth) {
    SourceSpan start = p->current->span;
    if (p->current->kind != TOK_LBRACE) {
        report(p, SYNTAX_ERROR, "expected '{' to start block.");
        return NULL;
    }
    if (depth >= MAX_BLOCK_DEPTH) {
        report(p, RESOURCE_ERROR, "block nesting limit exceeded.");
        return NULL;
    }
    p->current++;
    Stmt *body = ast_stmt(p->ast, STMT_BLOCK, start, p->error);
    if (!body) return NULL;
    while (!accept(p, TOK_RBRACE)) {
        if (p->current->kind == TOK_EOF) {
            report(p, SYNTAX_ERROR, "expected '}' to close block.");
            return NULL;
        }
        Stmt *child = statement(p, depth + 1);
        if (!child) return NULL;
        ast_append_stmt(&body->block, child);
    }
    body->span = through(start, p->current[-1].span);
    return body;
}

static bool binding(Parser *p, Stmt *stmt) {
    if (!identifier(p, &stmt->binding.name) ||
        !expect(p, TOK_ASSIGN, "expected '=' after variable name.")) return false;
    stmt->binding.value = parse_expression(p);
    return stmt->binding.value && expect(p, TOK_SEMICOLON, "expected ';' after value.");
}

static bool print_items(Parser *p, PrintList *list) {
    if (!expect(p, TOK_LPAREN, "expected '(' after 'print'.")) return false;
    if (p->current->kind == TOK_RPAREN) {
        report(p, SYNTAX_ERROR, "print requires at least one item.");
        return false;
    }
    do {
        if (p->current->kind == TOK_RPAREN || p->current->kind == TOK_COMMA) {
            report(p, SYNTAX_ERROR, "expected a print item here.");
            return false;
        }
        const Token *start = p->current;
        bool string = accept(p, TOK_STRING);
        PrintItem *item = ast_print_item(p->ast, string ? PRINT_STRING : PRINT_EXPR,
                                        start->span, p->error);
        if (!item) return false;
        if (string) {
            item->string.length = start->string.length;
            item->string.data = ast_copy(p->ast, start->string.data, start->string.length,
                                         start->span, p->error);
            if (!item->string.data) return false;
        } else {
            item->expr = parse_expression(p);
            if (!item->expr) return false;
            item->span = item->expr->span;
        }
        ast_append_item(list, item);
        if (string && precedence(p->current->kind)) {
            report(p, SYNTAX_ERROR, "a string cannot be part of an expression.");
            return false;
        }
    } while (accept(p, TOK_COMMA));
    return expect(p, TOK_RPAREN, "expected ',' or ')' after print item.") &&
           expect(p, TOK_SEMICOLON, "expected ';' after print statement.");
}

static bool control_flow(Parser *p, Stmt *stmt, unsigned depth) {
    if (!expect(p, TOK_LPAREN, "expected '(' before condition.")) return false;
    Expr *condition = parse_expression(p);
    if (!condition || !expect(p, TOK_RPAREN, "expected ')' after condition.")) return false;
    Stmt *body = block(p, depth);
    if (!body) return false;
    if (stmt->kind == STMT_WHILE) {
        stmt->loop.condition = condition;
        stmt->loop.body = body;
    } else {
        stmt->branch.condition = condition;
        stmt->branch.then_block = body;
        if (accept(p, TOK_ELSE)) {
            stmt->branch.else_block = block(p, depth);
            if (!stmt->branch.else_block) return false;
        }
    }
    return true;
}

static Stmt *statement(Parser *p, unsigned depth) {
    SourceSpan start = p->current->span;
    StmtKind kind;
    switch (p->current->kind) {
        case TOK_LBRACE: return block(p, depth);
        case TOK_ELSE:
            report(p, SYNTAX_ERROR, "unexpected 'else' without a matching 'if'.");
            return NULL;
        case TOK_RBRACE:
            report(p, SYNTAX_ERROR, "unmatched '}'.");
            return NULL;
        case TOK_LET: kind = STMT_LET; break;
        case TOK_IDENTIFIER: kind = STMT_ASSIGN; break;
        case TOK_PRINT: kind = STMT_PRINT; break;
        case TOK_IF: kind = STMT_IF; break;
        case TOK_WHILE: kind = STMT_WHILE; break;
        default:
            report(p, SYNTAX_ERROR, "expected a statement.");
            return NULL;
    }
    Stmt *stmt = ast_stmt(p->ast, kind, start, p->error);
    if (!stmt) return NULL;
    // Consume each statement keyword here. Assignments start directly with
    // the identifier, which binding() reads for both forms. block() owns braces.
    if (kind != STMT_ASSIGN) p->current++;
    if (kind == STMT_LET || kind == STMT_ASSIGN) {
        if (!binding(p, stmt)) return NULL;
    } else if (kind == STMT_PRINT) {
        if (!print_items(p, &stmt->print)) return NULL;
    } else if (!control_flow(p, stmt, depth)) {
        return NULL;
    }
    stmt->span = through(start, p->current[-1].span);
    return stmt;
}

bool parse(const Source *source, const TokenList *tokens, Ast *out, Diagnostic *error) {
    *out = (Ast){0};
    if (!tokens->count || tokens->items[tokens->count - 1].kind != TOK_EOF) {
        *error = (Diagnostic){SYNTAX_ERROR, {0}, "missing end-of-file token."};
        return false;
    }
    Parser p = {source, tokens->items, out, error};
    while (p.current->kind != TOK_EOF) {
        Stmt *stmt = statement(&p, 0);
        if (!stmt) {
            ast_free(out);
            return false;
        }
        ast_append_stmt(&out->program, stmt);
    }
    return true;
}
