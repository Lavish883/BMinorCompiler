// -O (a6): ast rewrites, repeated until nothing changes (see docs/A6_code_improvement.md).
// only literal kinds are checked (not types), because --print -O runs without the typechecker
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "cfold.h"

static bool is_integer(struct expr* e) {
    return e != NULL && e->kind == EXPR_INTEGER_LITERAL;
}

static bool is_double(struct expr* e) {
    return e != NULL && e->kind == EXPR_DOUBLE_LITERAL;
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

static bool to_double(struct expr* e, double value) {
    expr_delete(e->left);
    expr_delete(e->right);
    e->left = NULL;
    e->right = NULL;
    e->kind = EXPR_DOUBLE_LITERAL;
    e->double_literal = value;
    char text[32];
    snprintf(text, sizeof text, "%.17g", value);
    if (!strpbrk(text, ".e")) {
        strcat(text, ".0"); // 6 -> "6.0", so it still reads as a double
    }
    free((void*)e->lexeme);
    e->lexeme = strdup(text);
    return true;
}

static bool can_divide(long long left, long long right) {
    return right != 0 && !(left == LLONG_MIN && right == -1);
}

static long long int_power(long long base, long long exponent) {
    unsigned long long result = 1;
    unsigned long long b = base;
    for (; exponent > 0; exponent >>= 1) {
        if (exponent & 1) result *= b;
        b *= b;
    }
    return result;
}

static bool can_divide_double(double left, double right) {
    return right != 0.0 && !isnan(left) && !isnan(right);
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
    become(e, e->left);                                // e becomes (-x) or -x
    while (is_kind(e, EXPR_GROUP)) become(e, e->left); // ... then -x
    return become(e, e->left);                         // ... then x
}

// Simplifies e. Its operands are already simplified.
static bool cfold_node(struct expr* e) {
    bool is_left_integer = is_integer(e->left);
    bool is_right_integer = is_integer(e->right);
    bool are_both_integers = is_left_integer && is_right_integer;
    long long left = is_left_integer ? e->left->literal_value : 0;
    long long right = are_both_integers ? e->right->literal_value : 0;
    unsigned long long a = left;
    unsigned long long b = right;
    struct expr* l = e->left;
    struct expr* r = e->right;
    bool is_l_double = is_double(l);
    bool is_r_double = is_double(r);
    bool are_both_doubles = is_l_double && is_r_double;
    bool doubles = is_kind(l, EXPR_DOUBLE_LITERAL) && is_kind(r, EXPR_DOUBLE_LITERAL);
    double x = doubles ? l->double_literal : 0;
    double y = doubles ? r->double_literal : 0;
    bool is_l_leaf_node = l && !l->left && !l->right;
    bool is_r_leaf_node = r && !r->left && !r->right;

    switch (e->kind) {
        case EXPR_ADD:
            // For +0
            if (is_l_leaf_node && is_r_leaf_node) {
                if (is_right_integer && r->literal_value == 0) return become(e, l);
                if (is_left_integer && l->literal_value == 0) return become(e, r);
                if (is_r_double && r->double_literal == 0.0) return become(e, l);
                if (is_l_double && l->double_literal == 0.0) return become(e, r);
            }
            return (are_both_doubles && to_double(e, x + y)) ||
                   (are_both_integers && to_integer(e, a + b));
        case EXPR_SUB:
            // For x - 0
            if (is_l_leaf_node && is_r_leaf_node) {
                if (is_right_integer && r->literal_value == 0) return become(e, l);
                if (is_r_double && r->double_literal == 0.0) return become(e, l);
            }
            return (are_both_doubles && to_double(e, x - y)) ||
                   (are_both_integers && to_integer(e, a - b));
        case EXPR_MUL:
            // x * 1, 1 * x, x * 0, 0 * x
            if (is_l_leaf_node && is_r_leaf_node) {
                if (is_right_integer && r->literal_value == 1) return become(e, l);
                if (is_left_integer && l->literal_value == 1) return become(e, r);
                if (is_right_integer && r->literal_value == 0) return to_integer(e, 0);
                if (is_left_integer && l->literal_value == 0) return to_integer(e, 0);
                if (is_r_double && r->double_literal == 1.0) return become(e, l);
                if (is_l_double && l->double_literal == 1.0) return become(e, r);
                if (is_r_double && r->double_literal == 0.0) return to_double(e, 0.0);
                if (is_l_double && l->double_literal == 0.0) return to_double(e, 0.0);
            }
            return (are_both_doubles && to_double(e, x * y)) ||
                   (are_both_integers && to_integer(e, a * b));
        case EXPR_DIV:
            // For x / 1, 0 / x
            if (is_l_leaf_node && is_r_leaf_node) {
                if (is_right_integer && r->literal_value == 1) return become(e, l);
                if (is_left_integer && l->literal_value == 0 && r->literal_value != 0) return to_integer(e, 0);
                if (is_r_double && r->double_literal == 1.0) return become(e, l);
                // 0.0 / x is not folded: it is NaN when x is 0 at run time
            }
            return (are_both_doubles && can_divide_double(x, y) && to_double(e, x / y)) ||
                   (are_both_integers && can_divide(left, right) && to_integer(e, left / right));
        case EXPR_MODULO:
            if (is_right_integer && e->right->literal_value == 1 && is_l_leaf_node) {
                return to_integer(e, 0);
            }
            return are_both_integers && can_divide(left, right) && to_integer(e, left % right);
        case EXPR_POWER:
            if (is_l_leaf_node && is_r_leaf_node) {
                // x ^ 1
                if (is_right_integer && r->literal_value == 1) return become(e, l);
                if (is_r_double && r->double_literal == 1.0) return become(e, l);
                // x ^ 2
                if (is_right_integer && r->literal_value == 2 && is_kind(l, EXPR_NAME)) {
                    struct expr* copy = expr_create_name(strdup(l->name));
                    copy->symbol = l->symbol;
                    copy->type = type_copy(l->type);
                    expr_delete(r); // free the 2
                    e->right = copy;
                    e->kind = EXPR_MUL;
                    return true;
                }
                if (is_r_double && r->double_literal == 2.0) {
                    struct expr* new_mul = expr_create(EXPR_MUL, l, l);
                    *e = *new_mul;
                    free(new_mul);
                    return true;
                }
            }

            return (are_both_doubles && to_double(e, pow(x, y))) ||
                   (are_both_integers && to_integer(e, int_power(e->left->literal_value, e->right->literal_value)));
        case EXPR_POSITIVE:
            // TODO: +x

            return is_left_integer && to_integer(e, left);
        case EXPR_NEGATIVE:
            if (double_negation(e)) return true;
            return is_left_integer && to_integer(e, -a);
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
            } else if (l && r && l->kind == r->kind && (is_left_integer || is_kind(l, EXPR_CHAR_LITERAL) || is_kind(l, EXPR_BOOLEAN_LITERAL))) {
                c = (l->literal_value > r->literal_value) - (l->literal_value < r->literal_value);
            } else {
                return false;
            }
            bool results[] = {c < 0, c <= 0, c > 0, c >= 0, c == 0, c != 0}; // in expr_t order
            return to_literal(e, EXPR_BOOLEAN_LITERAL, results[e->kind - EXPR_LESS]);
        }
        case EXPR_AND:
        case EXPR_OR: {
            bool v = e->kind == EXPR_OR; // deciding value (false && x, true || x)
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
