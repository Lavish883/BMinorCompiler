#include <stdio.h>
#include <stdlib.h>

#include "stmt.h"
#include "helpers.h"
#include "scratch.h"
#include "label.h"

struct stmt* stmt_create(stmt_t kind, struct decl* decl, struct expr* init_expr,
                         struct expr* expr, struct expr* next_expr,
                         struct stmt* body, struct stmt* else_body,
                         struct stmt* next) {
    struct stmt* s = malloc(sizeof(struct stmt));
    if (!s) {
        printf("Error: failed to allocate memory for stmt\n");
        exit(1);
    }
    s->kind = kind;
    s->decl = decl;
    s->init_expr = init_expr;
    s->expr = expr;
    s->next_expr = next_expr;
    s->body = body;
    s->else_body = else_body;
    s->next = next;
    return s;
}

void stmt_delete(struct stmt* s) {
    if (!s) {
        return;
    }
    decl_delete(s->decl);
    expr_delete(s->init_expr);
    expr_delete(s->expr);
    expr_delete(s->next_expr);
    stmt_delete(s->body);
    stmt_delete(s->else_body);
    stmt_delete(s->next);
    free(s);
}

void print_if_and_for_body(struct stmt* body, int level) {
    if (body && body->kind == STMT_BLOCK) {
        // Gets rid of the curly braces since we already printed them before
        // calling this function
        stmt_print(body->body, level);
    } else {
        stmt_print(body, level);
    }
}

void stmt_print(struct stmt* s, int level) {
    if (!s) return;
    indent(level);
    switch (s->kind) {
        case STMT_EXPR:
            expr_print(s->expr, 0);
            printf(";\n");
            break;
        case STMT_DECL:
            decl_print(s->decl, 0); // handles its own semicolon and newline
            break;
        case STMT_IF:
            printf("if (");
            expr_print(s->expr, 0);
            printf(") {\n");
            print_if_and_for_body(s->body, level + 1);
            indent(level);
            printf("}\n");
            break;
        case STMT_IF_ELSE:
            printf("if (");
            expr_print(s->expr, 0);
            printf(") {\n");
            print_if_and_for_body(s->body, level + 1);
            indent(level);
            printf("}");
            if (s->else_body) {
                printf(" else {\n");
                print_if_and_for_body(s->else_body, level + 1);
                indent(level);
                printf("}");
            }
            printf("\n");
            break;
        case STMT_FOR:
            // "for (i = 0; i < 10; i++)", and "for (;;)" when all parts are empty
            printf("for (");
            if (s->init_expr) expr_print(s->init_expr, 0);
            printf(";");
            if (s->expr) {
                printf(" ");
                expr_print(s->expr, 0);
            }
            printf(";");
            if (s->next_expr) {
                printf(" ");
                expr_print(s->next_expr, 0);
            }
            printf(") {\n");
            print_if_and_for_body(s->body, level + 1);
            indent(level);
            printf("}\n");
            break;
        case STMT_PRINT:
            printf("print");
            if (s->expr) {
                printf(" ");
                expr_print(s->expr, 0);
            }
            printf(";\n");
            break;
        case STMT_RETURN:
            printf("return");
            if (s->expr) {
                printf(" ");
                expr_print(s->expr, 0);
            }
            printf(";\n");
            break;
        case STMT_BLOCK:
            printf("{\n");
            stmt_print(s->body, level + 1);
            indent(level);
            printf("}\n");
            break;
    }
    stmt_print(s->next, level);
}

void stmt_resolve(struct stmt* s) {
    if (!s) return;
    switch (s->kind) {
        case STMT_EXPR:
            expr_resolve(s->expr);
            break;
        case STMT_DECL:
            decl_resolve(s->decl);
            break;
        case STMT_IF:
            scope_enter();
            expr_resolve(s->expr);
            stmt_resolve(s->body);
            scope_exit();
            break;
        case STMT_IF_ELSE:
            expr_resolve(s->expr);
            scope_enter();
            stmt_resolve(s->body);
            scope_exit();

            scope_enter();
            stmt_resolve(s->else_body);
            scope_exit();
            break;
        case STMT_FOR:
            scope_enter();
            expr_resolve(s->init_expr);
            expr_resolve(s->expr);
            expr_resolve(s->next_expr);
            scope_enter();
            stmt_resolve(s->body);
            scope_exit();
            scope_exit();
            break;
        case STMT_PRINT:
            expr_resolve(s->expr);
            break;
        case STMT_RETURN:
            expr_resolve(s->expr);
            break;
        case STMT_BLOCK:
            scope_enter();
            stmt_resolve(s->body);
            scope_exit();
            break;
    }
    stmt_resolve(s->next);
}

void stmt_typecheck(struct stmt* s, struct symbol* func_sym) {
    if (!s) return;
    struct type* t;
    switch (s->kind) {
        case STMT_DECL:
            decl_typecheck(s->decl);
            break;
        case STMT_EXPR:
            type_delete(expr_typecheck(s->expr));
            break;
        case STMT_IF_ELSE: {
            t = expr_typecheck(s->expr);
            if (t->kind != TYPE_BOOLEAN) {
                printf("Error: if condition must be a boolean, check expression: ");
                expr_print(s->expr, 0);
                printf("\n");
                exit(1);
            }
            type_delete(t);
            stmt_typecheck(s->body, func_sym);
            stmt_typecheck(s->else_body, func_sym);
            break;
        }
        case STMT_FOR: {
            type_delete(expr_typecheck(s->init_expr));
            t = expr_typecheck(s->expr);
            if (s->expr && t->kind != TYPE_BOOLEAN) {
                printf("Error: condition must be a boolean, check expression: ");
                expr_print(s->expr, 0);
                printf("\n");
                exit(1);
            }
            type_delete(t);
            type_delete(expr_typecheck(s->next_expr));
            stmt_typecheck(s->body, func_sym);
            break;
        }
        case STMT_PRINT: {
            type_delete(expr_typecheck(s->expr));
            for (struct expr* arg = s->expr; arg; arg = arg->right) {
                if (!type_is_atomic(arg->left->type)) {
                    printf("Error: cannot print ");
                    expr_print(arg->left, 0);
                    printf(" of type ");
                    type_print(arg->left->type, 0);
                    printf("\n");
                    exit(1);
                }
            }
            break;
        }
        case STMT_RETURN: {
            if (!func_sym) {
                printf("Error: No symbol provided to check return type: ");
                expr_print(s->expr, 0);
                printf("\n");
                exit(1);
            }
            // a bare return has type void (Q2.1)
            t = s->expr ? expr_typecheck(s->expr) : type_create(TYPE_VOID, 0, 0, 0, false);
            if(func_sym->type->subtype->kind == TYPE_AUTO) {
                if (!type_is_atomic(t) && t->kind != TYPE_VOID) {
                    printf("Error: %s: cannot infer a return type from ", func_sym->name);
                    type_print(t, 0);
                    printf("\n");
                    exit(1);
                }
                func_sym->type->subtype->kind = t->kind;
            } else if (!type_equals(t, func_sym->type->subtype)) {
                printf("Error: Return expression type doesn't match function return type: ");
                expr_print(s->expr, 0);
                printf("\n");
                exit(1);
            }
            type_delete(t);
            break;
        }
        case STMT_BLOCK: {
            stmt_typecheck(s->body, func_sym);
            break;
        }
        case STMT_IF: {
            t = expr_typecheck(s->expr);
            if (t->kind != TYPE_BOOLEAN) {
                printf("Error: if condition must be boolean Check expression: ");
                expr_print(s->expr, 0);
                printf("\n");
                exit(1);
            }
            type_delete(t);
            stmt_typecheck(s->body, func_sym);
            break;
        }
    }
    stmt_typecheck(s->next, func_sym);
}

// Generates a statement and the ones after it
void stmt_codegen(struct stmt* s, struct decl* d) {
    if (!s) {
        return;
    }
    switch (s->kind) {
        case STMT_DECL:
            decl_codegen(s->decl);
            break;
        case STMT_EXPR:
            expr_codegen(s->expr);
            scratch_free(s->expr->reg);
            break;
        case STMT_IF:
        case STMT_IF_ELSE: {
            int else_label = label_create();
            int done_label = label_create();
            expr_codegen(s->expr);
            fprintf(fp, "cmpq $0, %s\n", scratch_name(s->expr->reg));
            scratch_free(s->expr->reg);
            fprintf(fp, "je %s\n", label_name(else_label));
            stmt_codegen(s->body, d);
            fprintf(fp, "jmp %s\n", label_name(done_label));
            fprintf(fp, "%s:\n", label_name(else_label));
            stmt_codegen(s->else_body, d);
            fprintf(fp, "%s:\n", label_name(done_label));
            break;
        }
        case STMT_RETURN:
            if (s->expr) { // not a bare return (doubles return in %xmm0)
                expr_codegen(s->expr);
                fprintf(fp, "movq %s, %s\n", scratch_name(s->expr->reg),
                        s->expr->type->kind == TYPE_DOUBLE ? "%xmm0" : "%rax");
                scratch_free(s->expr->reg);
            }
            fprintf(fp, "jmp .%s_epilogue\n", d->name);
            break;
        case STMT_FOR: {
            char* top_label = label_name(label_create());
            char* done_label = label_name(label_create());

            // free each register after its last use (so nested loops don't run out)
            if(s->init_expr) {
                expr_codegen(s->init_expr);
                scratch_free(s->init_expr->reg);
            }

            fprintf(fp, "%s:\n", top_label);
            if(s->expr)
            {
                expr_codegen(s->expr);
                fprintf(fp, "cmpq $0, %s\n", scratch_name(s->expr->reg));
                scratch_free(s->expr->reg);
                fprintf(fp, "je %s\n", done_label);
            }

            stmt_codegen(s->body, d);

            if(s->next_expr) {
                expr_codegen(s->next_expr);
                scratch_free(s->next_expr->reg);
            }

            fprintf(fp, "jmp %s\n", top_label);
            fprintf(fp, "%s:\n", done_label);

            free(top_label);
            free(done_label);
            }
            break;
        case STMT_PRINT:
            if(s->expr)
            {
                struct expr* e = s->expr;
                while(e)
                {
                    expr_codegen(e->left);
                    e->reg = e->left->reg;

                    fprintf(fp, "pushq %%r10\n");
                    fprintf(fp, "pushq %%r11\n");

                    switch(e->type->kind)
                    {
                        case TYPE_BOOLEAN:
                            fprintf(fp, "movq %s, %%rdi\n", scratch_name(e->reg));
                            fprintf(fp, "call print_boolean\n");
                            break;
                        case TYPE_CHARACTER:
                            fprintf(fp, "movq %s, %%rdi\n", scratch_name(e->reg));
                            fprintf(fp, "call print_character\n");
                            break;
                        case TYPE_INTEGER:
                            fprintf(fp, "movq %s, %%rdi\n", scratch_name(e->reg));
                            fprintf(fp, "call print_integer\n");
                            break;
                        case TYPE_STRING:
                            fprintf(fp, "movq %s, %%rdi\n", scratch_name(e->reg));
                            fprintf(fp, "call print_string\n");
                            break;
                        case TYPE_DOUBLE:
                            fprintf(fp, "movq %s, %%xmm0\n", scratch_name(e->reg));
                            fprintf(fp, "call print_double\n");
                            break;
                        default:
                            fprintf(fp, "Error: Non printable type passed to print");
                            type_print(e->type, 0);
                            fprintf(fp, "\n");
                            break;
                    }

                    fprintf(fp, "popq %%r11\n");
                    fprintf(fp, "popq %%r10\n");

                    scratch_free(e->reg);
                    e = e->right;
               }
            }
            break;
        case STMT_BLOCK:
            stmt_codegen(s->body, d);
            break;
    }
    stmt_codegen(s->next, d);
}
