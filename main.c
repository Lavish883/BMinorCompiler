#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "cfold.h"
#include "decl.h"
#include "helpers.h"
#include "stack.h"
#include "symbol.h"
#include "dead_branch_elim.h"
#include "parser.out.h"

extern FILE* yyin;
extern char* yytext;
extern int yylineno;
int yylex(void);
extern const char* const token_names[];
void print_scan_error(void);
struct decl* parser_result = NULL;
FILE* fp = NULL;

// Repeats the optimizations until none of them changes the ast.
static void optimize(struct decl* program) {
    bool changed = true;
    while (changed) {
        changed = decl_cfold(program);
        changed |= decl_dead_branch_elim(program);
    }
}

int main(int argc, char* argv[]) {
    // -O or -o for optimizations.
    bool should_optimize = false;
    int count = 0;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-O") == 0 || strcmp(argv[i], "-o") == 0) {
            should_optimize = true;
        } else {
            argv[count] = argv[i];
            count++;
        }
    }
    argc = count;

    if (argc < 3) {
        fprintf(stderr,
                "Usage:\n"
                "\t%s --scan BMINOR_SOURCE_FILE\n"
                "\t%s --parse BMINOR_SOURCE_FILE\n"
                "\t%s --print BMINOR_SOURCE_FILE [-O]\n"
                "\t%s --typecheck BMINOR_SOURCE_FILE\n"
                "\t%s --codegen BMINOR_SOURCE_FILE [ASSEMBLY_FILE] [-O]\n",
                argv[0], argv[0], argv[0], argv[0], argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "--scan") != 0 && strcmp(argv[1], "--parse") != 0 && strcmp(argv[1], "--print") != 0 && strcmp(argv[1], "--typecheck") != 0 && strcmp(argv[1], "--codegen") != 0) {
        fprintf(stderr, "%s: unknown option '%s' (expected --scan, --parse, --print, --typecheck or --codegen)\n", argv[0], argv[1]);
        return 1;
    }
#define file_name argv[2]

    yyin = fopen(file_name, "r");
    if (yyin == NULL) {
        perror(file_name);
        return 1;
    }

    int had_error = 0;

    if (strcmp(argv[1], "--scan") == 0) {
        for (;;) {
            const int token = yylex();
            if (token == TOKEN_EOF) break;
            if (token == TOKEN_ERROR) {
                print_scan_error();
                had_error = 1;
                continue;
            }
            fprintf(stderr, "token:'%s', text:`%s`, line:%d\n", token_names[token], yytext, yylineno);
        }
        return had_error;
    }

    // 1. Parse
    had_error = yyparse() != 0;
    if (fclose(yyin) == EOF) {
        perror(file_name);
        had_error = 1;
    }
    if (had_error) {
        decl_delete(parser_result);
        return 1;
    }

    // 2. Resolve and typecheck
    if (strcmp(argv[1], "--typecheck") == 0 || strcmp(argv[1], "--codegen") == 0) {
        scope_enter();
        decl_resolve(parser_result);
        scope_exit();
        decl_typecheck(parser_result);
    }

    // 3. Optimize
    if (should_optimize) {
        optimize(parser_result);
    }

    // 4. Write the result
    if (strcmp(argv[1], "--parse") == 0) {
        printf("Parsing completed successfully.\n");
    }

    if (strcmp(argv[1], "--print") == 0) {
        decl_print(parser_result, 0);
    }

    if (strcmp(argv[1], "--codegen") == 0) {
        // No ASSEMBLY_FILE: write the assembly to stdout.
        const char* out_name = argc >= 4 ? argv[3] : "<stdout>";
        fp = argc >= 4 ? fopen(argv[3], "w") : stdout;
        if (fp == NULL) {
            perror(out_name);
            return 1;
        }

        decl_codegen(parser_result);

        if (fp == stdout ? fflush(fp) == EOF : fclose(fp) == EOF) {
            perror(out_name);
            had_error = 1;
        }
    }

    decl_delete(parser_result);
    return had_error ? 1 : 0;
}
