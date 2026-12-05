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
    symbol_t kind = scope_level() > 1 ? SYMBOL_LOCAL : SYMBOL_GLOBAL;
    d->symbol = symbol_create(kind, d->type, d->name);
    expr_resolve(d->value);
    scope_bind(d->name, d->symbol);
    if (d->code) {
        // Prepare the scope with the function parameters
        type_resolve(d->type);
        stmt_resolve(d->code);
    }
    decl_resolve(d->next);
}

void array_init_typecheck(struct expr* e, struct type* type_expected, const char* name) {
    if (!e || !type_expected || !name) return;

    if (type_expected->kind != TYPE_ARRAY && type_expected->kind != TYPE_CARRAY) {
        printf("Error: %s a array init expression expects an array type\n", name);
        exit(1);
    }
    // [] -> size_defined = false
    if (!type_expected->size_defined) {

    }

    struct type* subtype = type_expected->subtype;
    struct expr* current = e->next; // 1st element (ARRAY_INIT -> next -> ...)
    long long count = 0;
    
    while (current) {
        struct expr* elem = current->left;

        if (elem->kind == EXPR_ARRAY_INIT) {
            array_init_typecheck(elem, subtype, name);
        } else {
            struct type* t = expr_typecheck(elem);
            if (!type_equals(t, subtype)) {
                printf("Error: %s: element %lld has type ", name, count);
                type_print(t, 0);
                printf(", expected ");
                type_print(subtype, 0);
                printf("\n");
                exit(1);
            }
            type_delete(t);
        }
        count++;
        current = current->next;
    }

    

    if (type_expected->size_defined && count != type_expected->array_size) {
        printf("Error: %s: array size mismatch, expected %lld elements, got %lld\n", name, type_expected->array_size, count);
        exit(1);
    }

    if (count > 0 && !type_expected->size_defined) {
        type_expected->array_size = count;
        type_expected->size_defined = true;
    }   
}

void decl_typecheck(struct decl* d) {
    if (!d) return;
    if (d->value) {
        struct type* t;
        if (d->value->kind == EXPR_ARRAY_INIT) {
            array_init_typecheck(d->value, d->symbol->type, d->name);
        } else {
            t = expr_typecheck(d->value);
            if (d->type->kind == TYPE_AUTO) {
                type_delete(d->symbol->type);
                d->symbol->type = type_copy(t);
            }

            if (!type_equals(t, d->symbol->type)) {
                printf("Error: %s initializer type doesn't match the declared type\n", d->name);
                exit(1);
            }
            type_delete(t);
        }
    } else if (d->code) {
        stmt_typecheck(d->code, d->symbol);
    }
    decl_typecheck(d->next);
}   
