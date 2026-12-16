#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "decl.h"
#include "helpers.h"
#include "stack.h"
#include "symbol.h"

#include "parser.out.h"

extern FILE* yyin;
extern char* yytext;
extern int yylineno;
int yylex(void);
extern const char* const token_names[];
void print_scan_error(void);
struct decl* parser_result = NULL;
FILE* fp = NULL;

int main(int argc, char* argv[]) {
    if (argc < 3 || (strcmp(argv[1], "--codegen") == 0 && argc < 4)) {
        fprintf(stderr,
                "Usage:\n"
                "\t%s --scan BMINOR_SOURCE_FILE\n"
                "\t%s --parse BMINOR_SOURCE_FILE\n"
                "\t%s --print BMINOR_SOURCE_FILE\n"
                "\t%s --typecheck BMINOR_SOURCE_FILE\n"
                "\t%s --codegen BMINOR_SOURCE_FILE ASSEMBLY_FILE\n",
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
    }

    if (strcmp(argv[1], "--parse") == 0) {
        had_error = yyparse() != 0;

        if (fclose(yyin) == EOF) {
            perror(argv[2]);
            had_error = 1;
        }

        if (!had_error) {
            printf("Parsing completed successfully.\n");
        }
    }

    if (strcmp(argv[1], "--print") == 0) {
        had_error = yyparse() != 0;

        if (!had_error) {
            decl_print(parser_result, 0);
        }

        if (fclose(yyin) == EOF) {
            perror(argv[2]);
            had_error = 1;
        }
    }

    if (strcmp(argv[1], "--typecheck") == 0 || strcmp(argv[1], "--codegen") == 0) {
        had_error = yyparse() != 0;

        if (!had_error) {
            scope_enter();
            decl_resolve(parser_result);
            scope_exit();
            decl_typecheck(parser_result);
        }

        if (fclose(yyin) == EOF) {
            perror(argv[2]);
            had_error = 1;
        } 
    }

    if (strcmp(argv[1], "--codegen") == 0 && !had_error) {
        fp = fopen(argv[3], "w");
        if (fp == NULL) {
            perror(argv[3]);
            return 1;
        }

        decl_codegen(parser_result);

        if (fclose(fp) == EOF) {
            perror(argv[3]);
            had_error = 1;
        }
    }

    decl_delete(parser_result);
    return had_error ? 1 : 0;
}
