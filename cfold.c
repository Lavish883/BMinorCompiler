// -O (a6): ast rewrites, repeated until nothing changes (see docs/A6_code_improvement.md).
// only literal kinds are checked (not types), because --print -O runs without the typechecker
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include "cfold.h"

static bool is_integer(struct expr* e) {
    return e != NULL && e->kind == EXPR_INTEGER_LITERAL;
}

// Turns e into an integer literal.
static bool to_integer(struct expr* e, long long value) {
    expr_delete(e->left);
    expr_delete(e->right);
    e->left = NULL;
    e->right = NULL;
    e->kind = EXPR_INTEGER_LITERAL;
    e->literal_value = value;
    return true;
}

static bool can_divide(long long left, long long right) {
    return right != 0 && !(left == LLONG_MIN && right == -1);
}

static bool is_kind(struct expr* e, expr_t kind) {
    return e != NULL && e->kind == kind;
}

// turns e into a literal of the given kind (keeps e's type)
static bool to_literal(struct expr* e, expr_t kind, long long value) {
    to_integer(e, value);
    e->kind = kind;
    return true;
}

// e is replaced by its operand child (the other operand is deleted; e's list next is kept)
static bool become(struct expr* e, struct expr* child) {
    struct expr* next = e->next;
    expr_delete(child == e->left ? e->right : e->left);
    type_delete(e->type);
    *e = *child;
    e->next = next;
    free(child);
    return true;
}

// -(-x) -> x and !(!x) -> x (also without parentheses)
static bool double_negation(struct expr* e) {
    struct expr* inner = e->left;
    while (is_kind(inner, EXPR_GROUP)) inner = inner->left;
    if (!is_kind(inner, e->kind)) return false;
    become(e, e->left);                                   // e becomes (-x) or -x
    while (is_kind(e, EXPR_GROUP)) become(e, e->left);    // ... then -x
    return become(e, e->left);                             // ... then x
}

// Simplifies e. Its operands are already simplified.
static bool cfold_node(struct expr* e) {
    bool is_left = is_integer(e->left);
    bool are_both = is_left && is_integer(e->right);
    long long left = is_left ? e->left->literal_value : 0;
    long long right = are_both ? e->right->literal_value : 0;
    unsigned long long a = left;
    unsigned long long b = right;
    struct expr* l = e->left;
    struct expr* r = e->right;
    bool doubles = is_kind(l, EXPR_DOUBLE_LITERAL) && is_kind(r, EXPR_DOUBLE_LITERAL);
    double x = doubles ? l->double_literal : 0;
    double y = doubles ? r->double_literal : 0;

    switch (e->kind) {
        case EXPR_ADD:
            // TODO: doubles, x + 0
            return are_both && to_integer(e, a + b);
        case EXPR_SUB:
            // TODO: doubles, x - 0
            return are_both && to_integer(e, a - b);
        case EXPR_MUL:
            // TODO: doubles, x * 1, x * 0 (but 0 * f() still has to call f for side effects)
            return are_both && to_integer(e, a * b);
        case EXPR_DIV:
            // TODO: doubles, x / 1
            return are_both && can_divide(left, right) && to_integer(e, left / right);
        case EXPR_MODULO:
            // TODO: x % 1
            return are_both && can_divide(left, right) && to_integer(e, left % right);
        case EXPR_POWER:
            // TODO: 2 ^ 3, x ^ 1, x ^ 2 to x * x
            return false;
        case EXPR_POSITIVE:
            // TODO: +x
            return is_left && to_integer(e, left);
        case EXPR_NEGATIVE:
            if (double_negation(e)) return true;
            return is_left && to_integer(e, -a);
        case EXPR_GROUP:
            // (literal), (name), ((x)) (other groups keep their parentheses)
            return l && ((!l->left && !l->right) || l->kind == EXPR_GROUP) && become(e, l);
        case EXPR_LESS:
        case EXPR_LESS_EQUAL:
        case EXPR_GREATER:
        case EXPR_GREATER_EQUAL:
        case EXPR_EQUAL:
        case EXPR_NOT_EQUAL: {
            // two literals of the same kind (not NaN): c is -1, 0 or 1
            int c;
            if (doubles && !isnan(x) && !isnan(y)) {
                c = (x > y) - (x < y);
            } else if (l && r && l->kind == r->kind && (is_left || is_kind(l, EXPR_CHAR_LITERAL) || is_kind(l, EXPR_BOOLEAN_LITERAL))) {
                c = (l->literal_value > r->literal_value) - (l->literal_value < r->literal_value);
            } else {
                return false;
            }
            bool results[] = {c < 0, c <= 0, c > 0, c >= 0, c == 0, c != 0};   // in expr_t order
            return to_literal(e, EXPR_BOOLEAN_LITERAL, results[e->kind - EXPR_LESS]);
        }
        case EXPR_AND:
        case EXPR_OR: {
            bool v = e->kind == EXPR_OR;   // deciding value (false && x, true || x)
            if (is_kind(l, EXPR_BOOLEAN_LITERAL)) return l->literal_value == v ? to_literal(e, EXPR_BOOLEAN_LITERAL, v) : become(e, r);
            return false;
        }
        case EXPR_NOT:
            // !true -> false, !false -> true
            if (double_negation(e)) return true;
            return is_kind(e->left, EXPR_BOOLEAN_LITERAL) && to_literal(e, EXPR_BOOLEAN_LITERAL, !e->left->literal_value);
        // Nothing to simplify
        case EXPR_ASSIGN:
        case EXPR_POST_INC:
        case EXPR_POST_DEC:
        case EXPR_HASH:
        case EXPR_ARRAY_ACCESS:
        case EXPR_ARRAY_INIT:
        case EXPR_ARRAY_ITEM:
        case EXPR_CALL:
        case EXPR_ARG:
        case EXPR_NAME:
        case EXPR_INTEGER_LITERAL:
        case EXPR_DOUBLE_LITERAL:
        case EXPR_BOOLEAN_LITERAL:
        case EXPR_CHAR_LITERAL:
        case EXPR_STRING_LITERAL:
            return false;
    }
    return false;
}

bool expr_cfold(struct expr* e) {
    if (!e) {
        return false;
    }
    bool changed = expr_cfold(e->left);
    changed |= expr_cfold(e->right);
    changed |= expr_cfold(e->next);
    changed |= cfold_node(e);
    return changed;
}

bool stmt_cfold(struct stmt* s) {
    if (!s) {
        return false;
    }
    bool changed = decl_cfold(s->decl);
    changed |= expr_cfold(s->init_expr);
    changed |= expr_cfold(s->expr);
    changed |= expr_cfold(s->next_expr);
    changed |= stmt_cfold(s->body);
    changed |= stmt_cfold(s->else_body);
    changed |= stmt_cfold(s->next);
    return changed;
}

bool decl_cfold(struct decl* d) {
    if (!d) {
        return false;
    }
    bool changed = expr_cfold(d->value);
    changed |= stmt_cfold(d->code);
    changed |= decl_cfold(d->next);
    return changed;
}
