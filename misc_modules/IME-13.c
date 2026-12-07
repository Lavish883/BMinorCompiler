#include "decl.h"
#include "expr.h"
#include "hash_table.h"
#include "stmt.h"
#include "symbol.h"
#include "type.h"
#include "stack.h"

int get_num_params(struct decl* d) {
    if (d->type->kind != TYPE_FUNCTION) return 0;
    int count = 0;
    struct param_list* p = d->type->params;
    while (p != NULL) {
        count++;
        p = p->next;
    }
}

int get_num_local_variables(struct decl* d) {
    if (d->type->kind != TYPE_FUNCTION) return 0;
    int count = 0;
    struct stmt* s = d->code;
    while (s != NULL) {
        if (s->kind == STMT_DECL) {
            count++;
        }
        s = s->next;
    }
    return count;
}

char arg_registers[] = {
    "%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"
};

extern FILE* fp; // Output file pointer for code generation
// Skeleton based on Thain section 11.6 ("Generating Declarations"), p. 193
void decl_codegen(struct decl* d) {
    if (!d) return;
    switch (d->type->kind) {
        // Declaring local and global integers, as an example... (see p. 193)
        case TYPE_INTEGER:
            // If it's a local integer with an initializer...
            if (d->symbol->kind == SYMBOL_LOCAL && d->value != NULL) {
                expr_codegen(d->value);
                fprintf(fp, "movq\t%s, %s\n", scratch_name(d->value->reg),
                        symbol_codegen(d->symbol));
                scratch_free(d->value->reg);
            }
            // If it's a global integer...
            if (d->symbol->kind == SYMBOL_GLOBAL) {
                fprintf(fp, ".data\n%s:\t.quad ", d->name);
                if (d->value)
                    expr_print(d->value);
                else
                    fprintf(fp, "0");
                fprintf(fp, "\n");
            }
            break;
        // Declaring a function...
        case TYPE_FUNCTION:
            fprintf(fp, "%s: \n", d->name);
            int num_of_params = get_num_params(d);
            int num_of_locals = get_num_local_variables(d);
            fprintf(fp,
                    "pushq %%rbp\n"
                    "movq  %%rsp, %%rbp\n"  
                    );

            for (int i = 0; i < num_of_params; i++) {
                fprintf(fp, "pushq %s", arg_registers[i]);
            }
            fprintf(fp, "subq $%d, %%rsp", num_of_locals * 8);

            fprintf(fp, 
                    "pushq %%rbx\n"
                    "pushq %%r12\n"
                    "pushq %%r13\n"
                    "pushq %%r14\n"
                    "pushq %%r15\n");

            stmt_codegen(d->code);
            fprintf(fp, "%s_epilogue: \n", d->name);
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
            // More cases, to be done later...
    }
    decl_codegen(d->next);
}
