#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symbol.h"
#include "type.h"

char* type_to_str_mapping[] = {
    "void",
    "boolean",
    "char",
    "integer",
    "string",
    "array",
    "function",
    "auto",
    "carray",
    "double"
};

struct type* type_create(type_t kind, struct type* subtype, struct param_list* params, long long array_size, bool size_defined) {
    struct type* t = malloc(sizeof(struct type));
    if (!t) {
        printf("Error: failed to allocate memory for type\n");
        exit(1);
    }
    t->kind = kind;
    t->subtype = subtype;
    t->params = params;
    t->array_size = array_size;
    t->size_defined = size_defined;
    return t;
}

void type_print(struct type* t, int indent) {
    if (!t) return;
    printf("%s", type_to_str_mapping[t->kind]);
    if (t->kind == TYPE_CARRAY || t->kind == TYPE_ARRAY) {
        printf(" [");
        if (t->size_defined) {
            printf("%lld", t->array_size);
        }
        printf("]");
    }
    if (t->subtype != NULL) {
        printf(" ");
    }
    type_print(t->subtype, indent);
    if (t->kind == TYPE_FUNCTION) {
        printf(" (");
        param_list_print(t->params, indent);
        printf(")");
    }
}
// We don't support dynamic arrays (expression at the size position)
// So, the only real use of type_resolve is setup the block with the parameters of a function inside the function type.
// x:integer = 5;
// seps: array [x+5] char
void type_resolve(struct type *t) {
    if (!t) return;
    if (t->kind == TYPE_FUNCTION) {
        param_list_resolve(t->params, 0);
    }
}
struct type *type_copy(struct type *t);
void type_delete(struct type *t);

bool type_equals(struct type *a, struct type *b)
{
    if (a == NULL && b == NULL) {
        return true;
    }
    if ((a != NULL && b == NULL) || (a == NULL && b != NULL)) {
        return false;
    }
    if ((a != NULL && b == NULL) || (a == NULL && b != NULL)) {
        return false;
    }
    // different root types
    if (a->kind != b->kind) {
        return false;
    }

    // array and carray subtypes
    if (a->kind == TYPE_ARRAY || a->kind == TYPE_CARRAY) {
        // size mismatch
        if (a->size_defined && b->size_defined && a->array_size != b->array_size){
            return false;
        }
        return type_equals(a->subtype, b->subtype);
    }
    // check function input/output types
    if(a->kind == TYPE_FUNCTION) {
        // Check output types
        if(!type_equals(a->subtype, b->subtype)) {
            return false;
        }

        // Check input types
        struct param_list *a_params = a->params;
        struct param_list *b_params = b->params;
        while(a_params != NULL && b_params != NULL) {
            if(!type_equals(a_params->type, b_params->type)) {
                return false;
            }
            a_params = a_params->next;
            b_params = b_params->next;
        }
        if(a_params != NULL || b_params != NULL) {
            return false;
        }
    }
    return true;
}

// Array initializers have type array, so we might need to coerce them to carrays
// Handles []
void type_coerce_array(struct type* declared, struct type* init) {
    while (declared && init &&
           (declared->kind == TYPE_ARRAY || declared->kind == TYPE_CARRAY) &&
           init->kind == TYPE_ARRAY) {
        /* coerce */
        init->kind = declared->kind;
        /* [] uses the given size */
        if (!declared->size_defined) {
            declared->array_size = init->array_size;
            declared->size_defined = true;
        }
        declared = declared->subtype;
        init = init->subtype;
    }
}

struct symbol* symbol_copy(struct symbol *s){
    struct symbol *copy = malloc(sizeof(struct symbol));
    if(s == NULL || copy == NULL){
        abort();
    }
    copy->kind = s->kind;
    copy->type = type_copy(s->type);
    copy->name = strdup(s->name);
    copy->which = s->which;
    return copy;
}

struct param_list *param_list_copy(struct param_list *p){
    if(p == NULL){
        return NULL;
    }
    struct param_list *copy = malloc(sizeof(struct param_list));
    if(copy == NULL){
        abort();
    }
    copy->name = strdup(p->name);
    copy->type = type_copy(p->type);
    copy->symbol = symbol_copy(p->symbol);
    copy->next = param_list_copy(p->next);
    return copy;
}

struct type* type_copy(struct type *t){
    if(t == NULL){
        return NULL;
    }
    struct type *copy = malloc(sizeof(struct type));
    if(copy == NULL){
        abort();
    }
    copy->kind = t->kind;
    copy->subtype = type_copy(t->subtype);
    copy->params = param_list_copy(t->params);
    copy->array_size =  t->array_size;
    copy->size_defined = t->size_defined;
    return copy;
}

void symbol_delete(struct symbol *s){
    if(s == NULL){
        return;
    }
    free(s->name);
    type_delete(s->type);
    free(s);
}

void param_list_delete(struct param_list *p){
    if(p == NULL){
        return;
    }
    free(p->name);
    type_delete(p->type);
    symbol_delete(p->symbol);
    param_list_delete(p->next);
    free(p);
}

void type_delete(struct type *t){
    if(t == NULL){
        return;
    }
    type_delete(t->subtype);
    param_list_delete(t->params);
    free(t);
}