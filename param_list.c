#include <stdio.h>
#include <stdlib.h>
#include "param_list.h"
#include "expr.h"
#include "symbol.h"

struct param_list* param_list_create(char* name, struct type* type, struct param_list* next) {
    struct param_list* p = malloc(sizeof(struct param_list));
    if (!p) {
        printf("Error: failed to allocate memory for param_list\n");
        exit(1);
    }
    p->name = name;
    p->type = type;
    p->symbol = NULL;
    p->next = next;
    return p;
}

void param_list_print(struct param_list* a, int indent) {
    if (!a) return;
    printf("%s: ", a->name);
    type_print(a->type, indent);
    if (a->next) {
        printf(", ");
        param_list_print(a->next, indent);
    }
}

void param_list_resolve(struct param_list* p_list, int which) {
    if (!p_list) return;
    if (scope_lookup_current(p_list->name)) {
        printf("Error: duplicate parameter %s\n", p_list->name);
        exit(1);
    }
    p_list->symbol = symbol_create(SYMBOL_PARAM, p_list->type, p_list->name, false);
    p_list->symbol->which = which;    
    scope_bind(p_list->name, p_list->symbol);
    param_list_resolve(p_list->next, which + 1);
}



/*
    (*) Note: param_list_typecheck is a helper function that is called by 
    decl_typecheck to determine whether the parameter list in a function prototype 
    declaration matches the parameter list in the function implementation declaration. It’s also 
    called by expr_typecheck to determine whether the parameter list in a function call 
    expression matches the parameter list in the function declaration. 
    If you prefer, you may implement two separate functions (e.g., param_list_compare 
    called by decl_typecheck, and param_list_fcall_compare called by 
    expr_typecheck.) 
*/

void param_list_compare(struct param_list* decl_p_list, struct symbol* fn_symbol) {
    struct param_list* decl_list_head = decl_p_list;
    struct param_list* def_p_list = fn_symbol->type->params;
    while(decl_p_list && def_p_list) {
        if(!type_equals(decl_p_list->type, def_p_list->type)) {
            printf("Error: Function definition types do not match function declaration types");
            printf("\n\tDefinition list:");
            param_list_print(fn_symbol->type->params, 0);
            printf("\n\tDeclaration list:");
            param_list_print(decl_list_head, 0);
            printf("\n");
            exit(1);
        }
        decl_p_list = decl_p_list->next;
        def_p_list = def_p_list->next;
    }
    if (!(decl_p_list == NULL && def_p_list == NULL)) {
        printf("Error: Function definition and function call have different number of parameters");
        printf("\n\tDefinition list:");
        param_list_print(fn_symbol->type->params, 0);
        printf("\n\tDeclaration list:");
        param_list_print(decl_list_head, 0);
        printf("\n");
        exit(1);
    }
}

// Compares param list definition and arg param list
void param_list_fcall_compare(struct expr* arg_expr_list, struct symbol* fn_symbol) {
    struct expr* arg_expr_head = arg_expr_list;
    struct param_list* def_p_list = fn_symbol->type->params;
    while(arg_expr_list && def_p_list) {
        struct type* t = expr_typecheck(arg_expr_list);
        
        if(!type_equals(t, def_p_list->type)) {
            printf("Error: Function definition types do not match function argument types");
            printf("\n\tDefinition list:");
            param_list_print(fn_symbol->type->params, 0);
            printf("\n\tArg list:");
            expr_print(arg_expr_head, 0);
            printf("\n");
            exit(1);
        }
        arg_expr_list = arg_expr_list->right;
        def_p_list = def_p_list->next;
    }
    if (!(arg_expr_list == NULL && def_p_list == NULL)) {
        printf("Error: Function definition and function call have different number of parameters");
        printf("\n\tDefinition list:");
        param_list_print(fn_symbol->type->params, 0);
        printf("\n\tArg list:");
        expr_print(arg_expr_head, 0);
        printf("\n");
        exit(1);
    }
}

// void foo(int bar) {
//     bar++;
//     printf(bar);
// }

// int main() {
//     int bar = 3;
//     int baz = 4;
//     foo(4);
// }

// main
//     int_decl baz 4
//     call foo
//         arg1 4
//
// fn_decl param_list
