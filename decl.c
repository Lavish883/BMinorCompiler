#include <stdio.h>
#include <stdlib.h>
#include "decl.h"
#include "type.h"
#include "helpers.h"
#include "param_list.h"
#include "stmt.h"

struct decl* decl_create(char* name, struct type* type, struct expr* value, struct stmt* code, struct decl* next) {
    struct decl* d = malloc(sizeof(struct decl));
    if (!d) {
        printf("Error: failed to allocate memory for decl\n");
        exit(1);
    }
    d->name = name;
    d->type = type;
    d->value = value;
    d->code = code;
    d->symbol = NULL;
    d->next = next;
    return d;
}

// The name and type are shared with the symbol, so they are not freed here
void decl_delete(struct decl* d) {
    if (!d) {
        return;
    }
    expr_delete(d->value);
    stmt_delete(d->code);
    decl_delete(d->next);
    free(d);
}

void decl_print(struct decl* d, int indent) {
    if (!d) return;
    printf("%s: ", d->name);
    type_print(d->type, indent);

    if (d->value != NULL && d->code == NULL) {
        printf(" = ");
        expr_print(d->value, indent);
        printf(";\n");
    } else if (d->code != NULL) {
        printf(" =\n");
        stmt_print(d->code, indent);
    } else {
        printf(";\n");
    }

    decl_print(d->next, indent);
}

void decl_resolve(struct decl* d) {
    if (!d) return;
    expr_resolve(d->value);
    bool defines = d->code || d->value;
    struct symbol* prev = scope_lookup_current(d->name);
    if (prev) {
        if (scope_level() > 1 || (prev->fn_defined && defines)) {
            printf("Error: %s is already declared in this scope\n", d->name);
            exit(1);
        }
        d->symbol = prev;
    } else {
        symbol_t kind = scope_level() > 1 ? SYMBOL_LOCAL : SYMBOL_GLOBAL;
        d->symbol = symbol_create(kind, d->type, d->name, false);
        scope_bind(d->name, d->symbol);
    }
    if (defines) {
        d->symbol->fn_defined = true;
    }
    if (d->code) {
        // Prepare the scope with the function parameters
        scope_enter();
        type_resolve(d->type);
        stmt_resolve(d->code->body);
        scope_exit();
    }
    decl_resolve(d->next);
}

// Global redeclarations must keep the same type, just like C.
static void decl_compare(struct decl* d) {
    struct type* first = d->symbol->type;
    if (d->type == first) {
        // d is the first declaration
        return; 
    }    
    if (d->type->kind == TYPE_FUNCTION && first->kind == TYPE_FUNCTION) {
        if (d->type->subtype->kind == TYPE_AUTO) {
            // auto: take the return type
            type_delete(d->type->subtype);
            d->type->subtype = type_copy(first->subtype);
        }
        if (type_equals(d->type->subtype, first->subtype)) {
            param_list_compare(d->type->params, d->symbol);
            return;
        }
    }
    if (!type_equals(d->type, first)) {
        printf("Error: %s: type differs from its earlier declaration\n", d->name);
        exit(1);
    }
}

void decl_typecheck(struct decl* d) {
    if (!d) return;
    if (d->value) {
        struct type* t = expr_typecheck(d->value);
        // Arrays can only be initialized by array initializers.
        if ((t->kind == TYPE_ARRAY || t->kind == TYPE_CARRAY) && d->value->kind != EXPR_ARRAY_INIT) {
            printf("Error: %s: an array can only be initialized with a list\n", d->name);
            exit(1);
        }
        if (d->type->kind == TYPE_AUTO) {
            // ban auto, void, and function variables
            if (t->kind == TYPE_VOID || t->kind == TYPE_FUNCTION || t->kind == TYPE_AUTO) {
                printf("Error: %s: cannot infer a variable type from ", d->name);
                type_print(t, 0);
                printf("\n");
                exit(1);
            }
            // auto: the declared type becomes the initializer's type
            bool is_first = d->symbol->type == d->type;
            type_delete(d->type);
            d->type = type_copy(t);
            if (is_first) {
                d->symbol->type = d->type;
            }
        }
        if (d->value->kind == EXPR_ARRAY_INIT) {
            // handles [] and carrays
            type_coerce_array(d->type, t);
        }
        decl_compare(d);
        if (!type_equals(t, d->type)) {
            printf("Error: %s: initializer has type ", d->name);
            type_print(t, 0);
            printf(", declared ");
            type_print(d->type, 0);
            printf("\n");
            exit(1);
        }
        type_delete(t);
    } else if (d->code) {
        decl_compare(d);
        stmt_typecheck(d->code, d->symbol);
        if (d->symbol->type->subtype->kind == TYPE_AUTO) {
            // no return statement
            d->symbol->type->subtype->kind = TYPE_VOID;
        }
    } else {
        for (struct type* t = d->type; t; t = t->subtype) {
            if (t->kind == TYPE_ARRAY || t->kind == TYPE_CARRAY) {
                /* no initializer: array size > 0 */
                if (!t->size_defined || t->array_size <= 0) {
                    printf("Error: %s: an array declaration needs a positive size\n", d->name);
                    exit(1);
                }
            } else {
                /* no initializer or body */
                if (t->kind == TYPE_AUTO ||
                    (t->kind == TYPE_FUNCTION && t->subtype && t->subtype->kind == TYPE_AUTO)) {
                    printf("Error: %s: auto needs an initializer or a body to infer from\n", d->name);
                    exit(1);
                }
                break;
            }
        }
        decl_compare(d);
    }
    decl_typecheck(d->next);
}

// Generates a global variable, a local variable or a function
void decl_codegen(struct decl* d) {
    // TODO
}
