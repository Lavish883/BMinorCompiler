#include <stdlib.h>
#include "dead_branch_elim.h"

static bool dead_branch_elim(struct stmt* s) {
    bool is_literal = s->expr && s->expr->kind == EXPR_BOOLEAN_LITERAL;
    if ((s->kind == STMT_IF || s->kind == STMT_IF_ELSE) && is_literal) {
        bool cond = s->expr->literal_value;
        struct stmt* keep = cond ? s->body : s->else_body;
        struct stmt* next = s->next;
        stmt_delete(cond ? s->else_body : s->body);   // the branch that never runs
        expr_delete(s->expr);
        if (keep) {
            *s = *keep;                 // s takes the kept statement's place in its list
            free(keep);
        } else {
            *s = (struct stmt){.kind = STMT_BLOCK};
        }
        s->next = next;
        return true;
    }
    if (s->kind == STMT_FOR && is_literal) {
        bool cond = s->expr->literal_value;
        expr_delete(s->expr);
        s->expr = NULL;
        if (cond) return true;          // for (init; true; next) -> for (init;; next)
        stmt_delete(s->body);           // never runs, and neither does next
        expr_delete(s->next_expr);
        s->body = NULL;
        s->next_expr = NULL;
        s->expr = s->init_expr;         // init still runs once
        s->init_expr = NULL;
        s->kind = s->expr ? STMT_EXPR : STMT_BLOCK;
        return true;
    }
    return false;
}

bool stmt_dead_branch_elim(struct stmt* s) {
    if (!s) {
        return false;
    }
    bool changed = decl_dead_branch_elim(s->decl);
    changed |= stmt_dead_branch_elim(s->body);
    changed |= stmt_dead_branch_elim(s->else_body);
    changed |= dead_branch_elim(s);
    changed |= stmt_dead_branch_elim(s->next);
    return changed;
}

bool decl_dead_branch_elim(struct decl* d) {
    if (!d) {
        return false;
    }
    bool changed = stmt_dead_branch_elim(d->code);
    changed |= decl_dead_branch_elim(d->next);
    return changed;
}
