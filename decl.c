#include <stdio.h>
#include <stdlib.h>
#include "decl.h"
#include "type.h"
#include "helpers.h"
#include "param_list.h"
#include "stmt.h"
#include "scratch.h"
#include "label.h"
#include "cfold.h"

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

int get_num_params(struct decl* d);
static int next_local = 0;   // stack slot for the next local in the function being resolved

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
        if (kind == SYMBOL_LOCAL) d->symbol->which = next_local++;
        if (kind == SYMBOL_LOCAL && (
            (d->type->kind == TYPE_ARRAY || d->type->kind == TYPE_CARRAY)
            || (d->type->kind == TYPE_AUTO  && d->value && d->value->kind == EXPR_ARRAY_INIT))) {
            // array: [length][elements] take the slots after its pointer ([] arrays: initializer size)
            next_local += d->type->array_size + 1;
            for (struct expr* i = d->type->size_defined || !d->value ? NULL : d->value->next; i; i = i->next) next_local++;
        }
        scope_bind(d->name, d->symbol);
    }
    if (defines) {
        d->symbol->fn_defined = true;
    }
    if (d->code) {
        next_local = get_num_params(d);   // locals go after the parameters
        // Prepare the scope with the function parameters
        scope_enter();
        type_resolve(d->type);
        stmt_resolve(d->code->body);
        scope_exit();
        d->symbol->which = next_local;    // frame size in slots (read by decl_codegen)
    }
    decl_resolve(d->next);
}

// Global redeclarations must keep the same type, just like C.
static void decl_compare(struct decl* d) {
    struct type* first = d->symbol->type;
    if (d->type->kind == TYPE_FUNCTION && first->kind == TYPE_FUNCTION) {
        if (d->type->subtype->kind == TYPE_AUTO) {
            // auto: take the return type, always atomic or void
            d->type->subtype->kind = first->subtype->kind;
        }
        param_list_compare(d->type->params, d->symbol);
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
        if (!type_is_atomic(t) && d->value->kind != EXPR_ARRAY_INIT) {
            printf("Error: %s: an initializer must be an atomic value or a list, not ", d->name);
            type_print(t, 0);
            printf("\n");
            exit(1);
        }
        if (d->type->kind == TYPE_AUTO) {
            // auto: becomes the initializer's type in place, as the symbol may share it
            struct type* inferred = type_copy(t);
            *d->type = *inferred;
            free(inferred);
        }
        // handles [] and carrays
        type_coerce_array(d->type, t);
        if (!type_equals(t, d->type)) {
            printf("Error: %s: initializer has type ", d->name);
            type_print(t, 0);
            printf(", declared ");
            type_print(d->type, 0);
            printf("\n");
            exit(1);
        }
        type_delete(t);
    } else if (!d->code) {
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
    }
    decl_compare(d);
    if (d->code) {
        stmt_typecheck(d->code, d->symbol);
        if (d->symbol->type->subtype->kind == TYPE_AUTO) {
            // no return statement
            d->symbol->type->subtype->kind = TYPE_VOID;
        }
    }
    decl_typecheck(d->next);
}

int get_num_params(struct decl* d) {
    if (d->type->kind != TYPE_FUNCTION) return 0;
    int count = 0;
    struct param_list* p = d->type->params;
    while (p != NULL) {
        count++;
        p = p->next;
    }
    return count;
}

// write constant initializer v (folded first: -5, (2*3), ...) as one .quad
// (a number, double bits, or the address of a string literal in .rodata)
static void data_value(struct decl* d, struct expr* v) {
    while (expr_cfold(v)) {}
    union { double d; long long i; } x = {.i = v ? v->literal_value : 0};
    if (!v || v->kind == EXPR_INTEGER_LITERAL || v->kind == EXPR_BOOLEAN_LITERAL || v->kind == EXPR_CHAR_LITERAL) {
        // number (or 0): x.i already set
    } else if (v->kind == EXPR_DOUBLE_LITERAL) {
        x.d = v->double_literal;
    } else if (v->kind == EXPR_NEGATIVE && v->left->kind == EXPR_DOUBLE_LITERAL) {
        x.d = -v->left->double_literal;   // cfold keeps negative doubles as -(literal)
    } else if (v->kind == EXPR_STRING_LITERAL) {
        char* str = label_name(label_create());
        fprintf(fp, ".section .rodata\n%s: .string %s\n.data\n.quad %s\n", str, v->string_literal, str);
        free(str);
        return;
    } else {
        fprintf(stderr, "Error: global %s must have a constant initializer\n", d->name);
        exit(1);
    }
    fprintf(fp, ".quad %lld\n", x.i);
}

// layout: [length][element 0][element 1]... (value: pointer to element 0,
// so #a is -8(ptr) and a[i] is 8*i(ptr))
static void array_decl_codegen(struct decl* d) {
    long long n = d->type->array_size;
    if (d->type->subtype->kind == TYPE_ARRAY || d->type->subtype->kind == TYPE_CARRAY) {
        fprintf(stderr, "Error: %s: arrays of arrays are not supported by code generation\n", d->name);
        exit(1);
    }
    struct expr* item = d->value ? d->value->next : NULL;
    if (d->symbol->kind == SYMBOL_GLOBAL) {
        char* data = label_name(label_create());
        fprintf(fp, ".data\n.quad %lld\n%s:\n", n, data);
        for (long long i = 0; i < n; i++, item = item ? item->next : NULL) data_value(d, item ? item->left : NULL);
        fprintf(fp, "%s: .quad %s\n", d->name, data);
        free(data);
        return;
    }
    // local: n + 1 slots after the pointer's slot (reserved by decl_resolve)
    int base = (d->symbol->which + (int)n + 1) * 8;   // element 0 at -base(%rbp)
    fprintf(fp, "movq $%lld, -%d(%%rbp)\n", n, base + 8);
    for (long long i = 0; i < n; i++, item = item ? item->next : NULL) {
        expr_codegen(item ? item->left : NULL);
        fprintf(fp, "movq %s, -%d(%%rbp)\n", item ? scratch_name(item->left->reg) : "$0", base - (int)i * 8);
        if (item) scratch_free(item->left->reg);
    }
    fprintf(fp, "leaq -%d(%%rbp), %%rax\nmovq %%rax, %s\n", base, symbol_codegen(d->symbol));
}

// Generates a global variable, a local variable or a function
void decl_codegen(struct decl* d) {
    if (!d) return;
    switch (d->type->kind) {
        // Declaring local and global integers, as an example... (see p. 193)
        case TYPE_INTEGER:
        case TYPE_BOOLEAN:
        case TYPE_CHARACTER:
        case TYPE_DOUBLE:
            // If it's a local integer with an initializer...
            if (d->symbol->kind == SYMBOL_LOCAL && d->value != NULL) {
                expr_codegen(d->value);
                fprintf(fp, "movq\t%s, %s\n", scratch_name(d->value->reg),
                        symbol_codegen(d->symbol));
                scratch_free(d->value->reg);
            }
            // If it's a global integer...
            if (d->symbol->kind == SYMBOL_GLOBAL) {
                fprintf(fp, ".data\n%s:\t", d->name);
                data_value(d, d->value);
            }
            break;
        // Declaring a function...
        case TYPE_FUNCTION:
            // A prototype has no code
            if (d->code == NULL) {
                break;
            }
            fprintf(fp, ".text\n");
            fprintf(fp, ".global " FUNCTION_PREFIX "%s\n", d->name);
            fprintf(fp, FUNCTION_PREFIX "%s: \n", d->name);
            int num_of_params = get_num_params(d);
            int slots = d->symbol->which;    // params, locals, local arrays (set by decl_resolve)
            fprintf(fp,
                    "pushq %%rbp\n"
                    "movq  %%rsp, %%rbp\n"
                    );

            // param i lives at -(i+1)*8(%rbp) (stack-passed params: 16(%rbp), 24(%rbp), ...)
            int counts[2] = {0, 0}, nstack = 0;
            for (struct param_list* p = d->type->params; p; p = p->next) {
                const char* r = arg_register(p->type, counts);
                if (!r) fprintf(fp, "pushq %d(%%rbp)\n", 16 + 8 * nstack++);
                else if (r[1] == 'x') fprintf(fp, "movq %s, %%rax\npushq %%rax\n", r);
                else fprintf(fp, "pushq %s\n", r);
            }
            // pad so the slots and the 5 pushes below keep %rsp 16-byte aligned at calls
            // (aligned after pushq %rbp; System V ABI)
            fprintf(fp, "subq $%d, %%rsp\n", (slots - num_of_params) * 8 + (slots + 5) % 2 * 8);

            fprintf(fp,
                    "pushq %%rbx\n"
                    "pushq %%r12\n"
                    "pushq %%r13\n"
                    "pushq %%r14\n"
                    "pushq %%r15\n");

            stmt_codegen(d->code, d);
            // a function without return returns 0
            fprintf(fp, "movq $0, %%rax\n");
            fprintf(fp, ".%s_epilogue: \n", d->name);
            fprintf(fp,
                    "popq %%r15\n"
                    "popq %%r14\n"
                    "popq %%r13\n"
                    "popq %%r12\n"
                    "popq %%rbx\n"
                    "movq %%rbp, %%rsp\n"
                    "popq %%rbp\n"
                    "ret\n");
            break;
        case TYPE_STRING: {
            // Handle a local string
            if (d->symbol->kind == SYMBOL_LOCAL) {
                if (d->value != NULL) {
                    expr_codegen(d->value);
                    fprintf(fp, "movq\t%s, %s\n", scratch_name(d->value->reg),
                            symbol_codegen(d->symbol));
                    scratch_free(d->value->reg);
                }
                break;
            }
            // Global string
            fprintf(fp, ".data\n");
            char* str_label = label_name(label_create());
            fprintf(fp, "%s: ", str_label);
            fprintf(fp, ".string %s\n",  d->value ? d->value->string_literal : "\"\"");
            fprintf(fp, "%s: .quad %s\n", d->name, str_label);
            free(str_label);
            }
            break;
        case TYPE_ARRAY:
        case TYPE_CARRAY:
            array_decl_codegen(d);
            break;
        case TYPE_VOID:
        case TYPE_AUTO:
            // a variable never has these types after typechecking
            break;
    }
    decl_codegen(d->next);
}
