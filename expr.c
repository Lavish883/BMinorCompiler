#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include "expr.h"
#include "symbol.h"
#include "param_list.h"
#include "helpers.h"
#include "scratch.h"
#include "label.h"

static void escape_string_chars(const char* input, char* output);

struct expr* expr_create(expr_t kind, struct expr* left, struct expr* right) {
    struct expr* e = malloc(sizeof(struct expr));
    if (!e) {
        printf("Error: failed to allocate memory for expr\n");
        exit(1);
    }
    e->kind = kind;
    e->left = left;
    e->right = right;
    e->type = NULL;
    e->name = NULL;
    e->literal_value = 0;
    e->double_literal = 0.0;
    e->lexeme = NULL;
    e->string_literal = NULL;
    e->symbol = NULL;
    e->next = NULL;
    return e;
}
struct expr* expr_create_array_init(struct expr* elements) {
    struct expr* e = expr_create(EXPR_ARRAY_INIT, NULL, NULL);
    e->next = elements;
    return e;
}

struct expr* expr_create_array_item(struct expr* element, struct expr* next) {
    struct expr* e = expr_create(EXPR_ARRAY_ITEM, element, NULL);
    e->next = next;
    return e;
}

struct expr* expr_create_name(const char* n) {
    struct expr* e = expr_create(EXPR_NAME, NULL, NULL);
    e->name = n;
    return e;
}

struct expr* expr_create_integer_literal(long long c) {
    struct expr* e = expr_create(EXPR_INTEGER_LITERAL, NULL, NULL);
    e->literal_value = c;
    return e;
}

struct expr* expr_create_double_literal(double c, const char* text) {
    struct expr* e = expr_create(EXPR_DOUBLE_LITERAL, NULL, NULL);
    e->double_literal = c;
    e->lexeme = text;
    return e;
}

struct expr* expr_create_boolean_literal(int c) {
    struct expr* e = expr_create(EXPR_BOOLEAN_LITERAL, NULL, NULL);
    e->literal_value = c;
    return e;
}

struct expr* expr_create_char_literal(char c) {
    struct expr* e = expr_create(EXPR_CHAR_LITERAL, NULL, NULL);
    e->literal_value = (unsigned char)c; // 0..255 whether char is signed or not
    return e;
}

struct expr* expr_create_string_literal(const char* str) {
    struct expr* e = expr_create(EXPR_STRING_LITERAL, NULL, NULL);
    e->string_literal = str;
    return e;
}

// The symbol is shared with other nodes, so it is not freed here
void expr_delete(struct expr* e) {
    if (!e) {
        return;
    }
    expr_delete(e->left);
    expr_delete(e->right);
    expr_delete(e->next);
    type_delete(e->type);
    free((void*)e->name);
    free((void*)e->lexeme);
    free((void*)e->string_literal);
    free(e);
}

// Used for simplifying code where an expr is just expr_left SOME_STRING expr_right
char* binary_operators_string[] = {
    "+",
    "-",
    "=",
    "||",
    "&&",
    "<",
    "<=",
    ">",
    ">=",
    "==",
    "!=",
    "*",
    "/",
    "%",
    "^"};

// The space for "- -x" != "--x"
char* unary_operators_string[] = {
    "+ ",
    "- ",
    "!",
    "#"};

static void expr_print_char_literal(unsigned char c) {
    switch (c) {
        case 7:
            printf("'\\a'");
            return;
        case 8:
            printf("'\\b'");
            return;
        case 27:
            printf("'\\e'");
            return;
        case 12:
            printf("'\\f'");
            return;
        case 10:
            printf("'\\n'");
            return;
        case 13:
            printf("'\\r'");
            return;
        case 9:
            printf("'\\t'");
            return;
        case 11:
            printf("'\\v'");
            return;
        case '\\':
            printf("'\\\\'");
            return;
        case '\'':
            printf("'\\''");
            return;
        default:
            break;
    }
    if (c >= 32 && c < 127)
        printf("'%c'", c);
    else
        printf("'\\0x%02x'", c);
}

static void expr_print_double_literal(const char* s) {
    while (s[0] == '0' && isdigit((unsigned char)s[1])) s++;
    while (isdigit((unsigned char)*s)) putchar(*s++);
    if (*s == '.') {
        const char* frac = ++s;
        while (isdigit((unsigned char)*s)) s++;
        const char* end = s;
        while (end > frac + 1 && end[-1] == '0') end--;
        printf(".%.*s", (int)(end - frac), frac);
    }
    if (*s == 'e' || *s == 'E') {
        s++;
        int negative = *s == '-';
        if (*s == '-' || *s == '+') s++;
        while (s[0] == '0' && isdigit((unsigned char)s[1])) s++;
        printf("e%s%s", negative && *s != '0' ? "-" : "", s);
    }
}

void expr_print(struct expr* e, int indent) {
    if (!e) return;
    switch (e->kind) {
        case (EXPR_ARRAY_INIT): {
            printf("{ ");
            expr_print(e->next, indent);
            printf(" }");
            break;
        }
        case (EXPR_ARRAY_ITEM): {
            expr_print(e->left, indent);
            if (e->next) {
                printf(", ");
                expr_print(e->next, indent);
            }
            break;
        }
        case (EXPR_CALL): {
            expr_print(e->left, indent);
            printf("(");
            expr_print(e->right, indent);
            printf(")");
            break;
        }
        case (EXPR_ARG): {
            expr_print(e->left, indent);
            if (e->right) {
                printf(", ");
                expr_print(e->right, indent);
            }
            break;
        }
        case (EXPR_NAME): {
            printf("%s", e->name);
            break;
        }
        case (EXPR_ARRAY_ACCESS): {
            expr_print(e->left, indent);
            printf("[");
            expr_print(e->right, indent);
            printf("]");
            break;
        }
        case (EXPR_POST_INC): {
            expr_print(e->left, indent);
            printf("++");
            break;
        }
        case (EXPR_POST_DEC): {
            expr_print(e->left, indent);
            printf("--");
            break;
        }
        case (EXPR_CHAR_LITERAL): {
            expr_print_char_literal((unsigned char)e->literal_value);
            break;
        }
        case (EXPR_INTEGER_LITERAL): {
            printf("%lld", e->literal_value);
            break;
        }
        case (EXPR_DOUBLE_LITERAL): {
            expr_print_double_literal(e->lexeme);
            break;
        }
        case (EXPR_BOOLEAN_LITERAL): {
            printf("%s", e->literal_value ? "true" : "false");
            break;
        }
        case (EXPR_STRING_LITERAL): {
            printf("%s", e->string_literal);
            break;
        }
        case (EXPR_GROUP): {
            printf("(");
            expr_print(e->left, indent);
            printf(")");
            break;
        }
        // assume binary operator or unary operator
        default: {
            if (e->left != NULL && e->right != NULL) {
                expr_print(e->left, indent);
                printf(" %s ", binary_operators_string[e->kind]);
                expr_print(e->right, indent);
                break;
            }
            printf("%s", unary_operators_string[e->kind - EXPR_POSITIVE]);
            expr_print(e->left, indent);
            break;
        }
    }
    // printf(" %d \n", e->kind);
}

void expr_resolve(struct expr* e) {
    if (!e) return;
    if (e->kind == EXPR_NAME) {
        e->symbol = scope_lookup(e->name);
        if (!e->symbol) {
            printf("Name %s not in scope\n", e->name);
            exit(1);
        }
    }
    expr_resolve(e->left);
    expr_resolve(e->right);
    // follow the other elements in things like init array exprs
    expr_resolve(e->next);
}

// Only variables, parameters and array elements can be changed
static bool expr_is_assignable(struct expr* e) {
    while (e->kind == EXPR_GROUP) {
        e = e->left;
    }
    if (e->kind == EXPR_NAME) {
        // the name of a function is a label, not a variable
        return e->type->kind != TYPE_FUNCTION || e->symbol->kind == SYMBOL_PARAM;
    }
    return e->kind == EXPR_ARRAY_ACCESS;
}

struct type* expr_typecheck(struct expr* e) {
    if (!e) return NULL;
    struct type* lt = expr_typecheck(e->left);
    struct type* rt = expr_typecheck(e->right);
    struct type* result;
    switch (e->kind) {
        case EXPR_INTEGER_LITERAL:
            // type_t kind, struct type *subtype, struct param_list *params, long long array_size, bool size_defined
            result = type_create(TYPE_INTEGER, 0, 0, 0, false);
            break;
        case EXPR_STRING_LITERAL:
            result = type_create(TYPE_STRING, 0, 0, 0, false);
            break;
        case EXPR_SUB:
        case EXPR_ADD:
        case EXPR_MUL:
        case EXPR_DIV:
            // Adriano: Double check how are freeing lt, rt, and result.
            if (!(lt->kind == TYPE_INTEGER || lt->kind == TYPE_DOUBLE)) {
                /* display an error */
                printf("Error: Invalid type for arithmetic operation: ");
                type_print(lt, 0);
                printf("\n");
                exit(1);
            }
            if (!(rt->kind == TYPE_INTEGER || rt->kind == TYPE_DOUBLE)) {
                /* display an error */
                printf("Error: Invalid type for arithmetic operation: ");
                type_print(rt, 0);
                printf("\n");
                exit(1);
            }
            if (lt->kind != rt->kind) {
                printf("Error: Attempting to do arithmetic on 2 incompatible types");
                exit(1);
            }
            result = type_copy(lt);
            break;
        case EXPR_ASSIGN:
            if (!expr_is_assignable(e->left)) {
                printf("Error: Invalid left hand side of assignment expression: ");
                expr_print(e->left, 0);
                printf("\n");
                exit(1);
            }

            // Adriano: I think we need to break here.
            if (type_equals(lt, rt)) {
                result = type_copy(lt);
                break;
            }

            printf("Error: Mismatched types for assignment expression");
            printf("\n\tExpected: ");
            type_print(lt, 0);
            printf("\n\tFound: ");
            type_print(rt, 0);
            printf("\n");
            exit(1);
        case EXPR_OR:
        case EXPR_AND: {
            if (lt->kind != TYPE_BOOLEAN) {
                printf("Error: Invalid type for logical operation: ");
                type_print(lt, 0);
                printf("\n");
                exit(1);
            }
            if (rt->kind != TYPE_BOOLEAN) {
                printf("Error: Invalid type for logical operation: ");
                type_print(rt, 0);
                printf("\n");
                exit(1);
            }
            result = type_create(TYPE_BOOLEAN, 0, 0, 0, false);
            break;
        }
        case EXPR_LESS:
        case EXPR_LESS_EQUAL:
        case EXPR_GREATER:
        case EXPR_GREATER_EQUAL:
            if (!(lt->kind == TYPE_INTEGER || lt->kind == TYPE_DOUBLE)) {
                /* display an error */
                printf("Error: Invalid type for comparison operation: ");
                type_print(lt, 0);
                printf("\n");
                exit(1);
            }
            if (!(rt->kind == TYPE_INTEGER || rt->kind == TYPE_DOUBLE)) {
                /* display an error */
                printf("Error: Invalid type for comparison operation: ");
                type_print(rt, 0);
                printf("\n");
                exit(1);
            }
            if (lt->kind != rt->kind) {
                printf("Attempting to do comparison on 2 incompatible types");
                exit(1);
            }
            result = type_create(TYPE_BOOLEAN, 0, 0, 0, false);
            break;
        case EXPR_EQUAL:
        case EXPR_NOT_EQUAL: {
            if (!type_equals(lt, rt)) {
                printf("Error: Mismatched types for equality expression");
                printf("\n\tLeft: ");
                type_print(lt, 0);
                printf("\n\tRight: ");
                type_print(rt, 0);
                printf("\n");
                exit(1);
            }
            if (lt->kind == TYPE_VOID ||
                lt->kind == TYPE_ARRAY ||
                lt->kind == TYPE_CARRAY ||
                lt->kind == TYPE_FUNCTION) {
                printf("Error: Invalid type for equality expression: ");
                type_print(lt, 0);
                printf("\n");
                exit(1);
            }
            result = type_create(TYPE_BOOLEAN, 0, 0, 0, false);
            break;
        }
        case EXPR_MODULO:
            if (lt->kind != TYPE_INTEGER || rt->kind != TYPE_INTEGER) {
                printf("Error: Modulus operator requires two integer operands: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }

            result = type_copy(lt);
            break;
        case EXPR_POWER:
            if ((lt->kind != TYPE_INTEGER && lt->kind != TYPE_DOUBLE) || rt->kind != TYPE_INTEGER) {
                printf("Error: Exponent operator requires a numeric base and an integer power: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }

            result = type_copy(lt);
            break;
        case EXPR_POSITIVE:
        case EXPR_NEGATIVE: {
            if (lt->kind != TYPE_INTEGER && lt->kind != TYPE_DOUBLE) {
                printf("Error: Unary plus/minus operator requires a numeric operand: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_copy(lt);
            break;
        }
        case EXPR_NOT: {
            if (lt->kind != TYPE_BOOLEAN) {
                printf("Error: Unary not operator requires a boolean operand: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_copy(lt);
            break;
        }
        case EXPR_HASH: {
            if (lt->kind != TYPE_ARRAY) {
                printf("Error: Hash operator requires an array operand: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_create(TYPE_INTEGER, 0, 0, 0, false);
            break;
        }
        case EXPR_POST_DEC:
        case EXPR_POST_INC: {
            if (!expr_is_assignable(e->left) || lt->kind != TYPE_INTEGER) {
                printf("Error: Post-increment and decrement operators require an integer variable or array element: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_create(TYPE_INTEGER, 0, 0, 0, false);
            break;
        }
        case EXPR_ARRAY_ACCESS: {
            if (lt->kind == TYPE_ARRAY || lt->kind == TYPE_CARRAY) {
                if (rt->kind != TYPE_INTEGER) {
                    printf("Error: Array index must be an integer: ");
                    expr_print(e, 0);
                    printf("\n");
                    exit(1);
                }
                result = type_copy(lt->subtype);
            } else {
                printf("Error: Attempting to index a non-array type: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            break;
        }
        case EXPR_NAME:
            if (e->symbol == NULL) {
                printf("Use of %s before declaration at ", e->name);
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_copy(e->symbol->type);
            break;
        case EXPR_DOUBLE_LITERAL:
            result = type_create(TYPE_DOUBLE, 0, 0, 0, false);
            break;
        case EXPR_BOOLEAN_LITERAL:
            result = type_create(TYPE_BOOLEAN, 0, 0, 0, false);
            break;
        case EXPR_CHAR_LITERAL:
            result = type_create(TYPE_CHARACTER, 0, 0, 0, false);
            break;
        case EXPR_ARRAY_INIT: {
            struct expr* current = e->next;
            struct type* prev_type = NULL;
            long long size = 0;
            // a: array[3] integer = {1, 2, 3, 4}
            // ARRAY_INIT = {
            //      next: ARRAY_ITEM -> left: 1
            //            next: ARRAY_ITEM -> left: 2
            // The real check against an array decl happens at decl_typecheck
            // here we only check if each element is valid
            while (current) {
                struct type* current_type = expr_typecheck(current);
                // Nested arrays must be written as nested lists, not array values
                if (!type_is_atomic(current_type) && current->left->kind != EXPR_ARRAY_INIT) {
                    printf("Error: a list element must be an atomic value or a list: ");
                    expr_print(current->left, 0);
                    printf("\n");
                    exit(1);
                }
                // If we have a previous type, we must be equal to it
                if (prev_type && !type_equals(current_type, prev_type)) {
                    printf("Error: Heterogeneous array: ");
                    expr_print(e, 0);
                    printf("\n");
                    exit(1);
                }
                // Free the last type, and update pointers
                type_delete(prev_type);
                prev_type = current_type;
                current = current->next;
                size++;
            }
            // We can't have empty arrays
            if (size == 0) {
                printf("Error: empty array: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            result = type_create(TYPE_ARRAY, prev_type, 0, size, true);
            break;
        }
        case EXPR_ARRAY_ITEM:
            //  need to follow next, we do this in EXPR_ARRAY_INIT
            result = type_copy(lt);
            break;
        case EXPR_CALL:
            // Get the type of the function
            // Extract the parameter list from the function type
            // for the argument list, a list of expressions
            // check pairwise with the parameter list
            if (lt->kind != TYPE_FUNCTION) {
                printf("Error: Attempting to call a non-function type: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            if (lt->subtype->kind == TYPE_AUTO) {
                printf("Error: the return type of this call is not known yet: ");
                expr_print(e, 0);
                printf("\n");
                exit(1);
            }
            param_list_fcall_compare(e->right, lt->params);
            result = type_copy(lt->subtype);
            break;
        case EXPR_ARG:
            result = type_copy(lt);
            break;
        case EXPR_GROUP:
            result = type_copy(lt);
            break;
    }
    type_delete(lt);
    type_delete(rt);
    // the caller frees result, so keep a copy for code generation
    type_delete(e->type);
    e->type = type_copy(result);
    return result;
}

// address of array element e (EXPR_ARRAY_ACCESS) into e->reg. array (not carray) indexes
// are checked against the length (unsigned compare, so negatives fail too); a bad index aborts
static void array_address_codegen(struct expr* e) {
    expr_codegen(e->left);
    expr_codegen(e->right);
    const char* base = scratch_name(e->left->reg);
    const char* index = scratch_name(e->right->reg);
    if (e->left->type->kind == TYPE_ARRAY) {
        char* ok = label_name(label_create());
        fprintf(fp, "cmpq -8(%s), %s\njb %s\nmovq %s, %%rdi\nmovq -8(%s), %%rsi\ncall bminor_array_bounds_error\n%s:\n",
                base, index, ok, index, base, ok);
        free(ok);
    }
    fprintf(fp, "leaq (%s,%s,8), %s\n", base, index, base);
    scratch_free(e->right->reg);
    e->reg = e->left->reg;
}

static bool is_double(struct expr* e) {
    return e->type && e->type->kind == TYPE_DOUBLE;
}

// doubles live in scratch registers (IEEE 754 bits), moved to %xmm0/%xmm1 for
// arithmetic and comparisons (returns false otherwise)
static bool double_codegen(struct expr* e) {
    static const char* ops[EXPR_GROUP + 1] = {
        [EXPR_ADD] = "addsd %xmm1, %xmm0\nmovq %xmm0", [EXPR_SUB] = "subsd %xmm1, %xmm0\nmovq %xmm0",
        [EXPR_MUL] = "mulsd %xmm1, %xmm0\nmovq %xmm0", [EXPR_DIV] = "divsd %xmm1, %xmm0\nmovq %xmm0",
        // comparisons use above (a < b as b > a): NaN sets carry, zero and parity flags
        // (so every NaN comparison except != is false)
        [EXPR_LESS] = "ucomisd %xmm0, %xmm1\nseta %al\nmovzbq %al",
        [EXPR_LESS_EQUAL] = "ucomisd %xmm0, %xmm1\nsetae %al\nmovzbq %al",
        [EXPR_GREATER] = "ucomisd %xmm1, %xmm0\nseta %al\nmovzbq %al",
        [EXPR_GREATER_EQUAL] = "ucomisd %xmm1, %xmm0\nsetae %al\nmovzbq %al",
        [EXPR_EQUAL] = "ucomisd %xmm1, %xmm0\nsete %al\nsetnp %cl\nandb %cl, %al\nmovzbq %al",
        [EXPR_NOT_EQUAL] = "ucomisd %xmm1, %xmm0\nsetne %al\nsetp %cl\norb %cl, %al\nmovzbq %al",
    };
    if (!ops[e->kind] || !is_double(e->left)) return false;
    expr_codegen(e->left);
    expr_codegen(e->right);
    const char* r = scratch_name(e->left->reg);
    fprintf(fp, "movq %s, %%xmm0\nmovq %s, %%xmm1\n%s, %s\n", r, scratch_name(e->right->reg), ops[e->kind], r);
    scratch_free(e->right->reg);
    e->reg = e->left->reg;
    return true;
}

// Generates an expression and leaves its value in a scratch register
void expr_codegen(struct expr* e) {
    if (!e) {
        return;
    }
    if (double_codegen(e)) {
        return;
    }
    switch (e->kind) {
        // Leaf node: allocate register and load value.
        case EXPR_NAME:
            e->reg = scratch_alloc();
            fprintf(fp, "movq %s, %s\n", symbol_codegen(e->symbol), scratch_name(e->reg));
            break;
        // Interior node: generate children, then add them.
        case EXPR_ADD:
        case EXPR_SUB:
            expr_codegen(e->left);
            expr_codegen(e->right);
            // "subq right, left" means left = left - right
            fprintf(fp, "%s %s, %s\n", e->kind == EXPR_ADD ? "addq" : "subq",
                    scratch_name(e->right->reg), scratch_name(e->left->reg));
            e->reg = e->left->reg;
            scratch_free(e->right->reg);
            break;
        case EXPR_ASSIGN: {
            struct expr* target = e->left;
            while (target->kind == EXPR_GROUP) target = target->left;
            if (target->kind == EXPR_ARRAY_ACCESS) array_address_codegen(target); // a[i] = value
            expr_codegen(e->right);
            if (target->kind == EXPR_ARRAY_ACCESS) {
                fprintf(fp, "movq %s, (%s)\n", scratch_name(e->right->reg), scratch_name(target->reg));
                scratch_free(target->reg);
            } else {
                fprintf(fp, "movq %s, %s\n", scratch_name(e->right->reg), symbol_codegen(target->symbol));
            }
            e->reg = e->right->reg;
            }
            break;
        case EXPR_MUL:
            expr_codegen(e->left);
            expr_codegen(e->right);

            // two-operand imulq: right *= left (leaves %rax/%rdx alone)
            fprintf(fp, "imulq %s, %s\n", scratch_name(e->left->reg), scratch_name(e->right->reg));

            e->reg = e->right->reg;
            scratch_free(e->left->reg);
            break;
        case EXPR_DIV:
        case EXPR_MODULO:
            expr_codegen(e->left);
            expr_codegen(e->right);

            fprintf(fp, "movq %s, %%rax\n", scratch_name(e->left->reg));
            fprintf(fp, "cqto\n");
            fprintf(fp, "idivq %s\n", scratch_name(e->right->reg));
            fprintf(fp, "movq %s, %s\n", e->kind == EXPR_DIV ? "%rax" : "%rdx",
                    scratch_name(e->right->reg));

            e->reg = e->right->reg;
            scratch_free(e->left->reg);
            break;
        case EXPR_POWER: {
            // result = 1 (or 1.0) times base, exponent times; x^0 == 1
            expr_codegen(e->left);
            expr_codegen(e->right);
            int result = scratch_alloc();
            const char* base = scratch_name(e->left->reg);
            const char* exponent = scratch_name(e->right->reg);
            const char* res = scratch_name(result);
            char* loop = label_name(label_create());
            char* done = label_name(label_create());

            // doubles: base ^ -n == (1.0 / base) ^ n
            if (is_double(e)) {
                char* positive = label_name(label_create());
                fprintf(fp, "cmpq $0, %s\njge %s\nnegq %s\n", exponent, positive, exponent);
                fprintf(fp, "movabsq $0x3ff0000000000000, %%rax\nmovq %%rax, %%xmm0\n");
                fprintf(fp, "movq %s, %%xmm1\ndivsd %%xmm1, %%xmm0\nmovq %%xmm0, %s\n", base, base);
                fprintf(fp, "%s:\n", positive);
                free(positive);
            }

            fprintf(fp, is_double(e) ? "movabsq $0x3ff0000000000000, %s\n" : "movq $1, %s\n", res);
            fprintf(fp, "%s:\ncmpq $0, %s\njle %s\n", loop, exponent, done);
            if (is_double(e))
                fprintf(fp, "movq %s, %%xmm0\nmovq %s, %%xmm1\nmulsd %%xmm1, %%xmm0\nmovq %%xmm0, %s\n", res, base, res);
            else
                fprintf(fp, "imulq %s, %s\n", base, res);
            fprintf(fp, "decq %s\njmp %s\n%s:\n", exponent, loop, done);

            e->reg = result;
            scratch_free(e->left->reg);
            scratch_free(e->right->reg);
            free(loop);
            free(done);
            }
            break;
        case EXPR_POSITIVE:
        case EXPR_NEGATIVE:
            expr_codegen(e->left);
            if(e->kind == EXPR_NEGATIVE)
                fprintf(fp, is_double(e) ? "btcq $63, %s\n" : "negq %s\n", scratch_name(e->left->reg));

            e->reg = e->left->reg;
            break;
        case EXPR_POST_INC:
        case EXPR_POST_DEC: {
            // value is the old one (load it, then update the variable or element in memory)
            const char* op = e->kind == EXPR_POST_INC ? "incq" : "decq";
            struct expr* target = e->left;
            while (target->kind == EXPR_GROUP) target = target->left;
            if (target->kind == EXPR_ARRAY_ACCESS) {
                array_address_codegen(target);
                e->reg = scratch_alloc();
                fprintf(fp, "movq (%s), %s\n", scratch_name(target->reg), scratch_name(e->reg));
                fprintf(fp, "%s (%s)\n", op, scratch_name(target->reg));
                scratch_free(target->reg);
                break;
            }
            expr_codegen(e->left);
            char* sym_code = symbol_codegen(target->symbol);
            fprintf(fp, "%s %s\n", op, sym_code);
            free(sym_code);
            e->reg = e->left->reg;
            }
            break;
        case EXPR_LESS:
        case EXPR_LESS_EQUAL:
        case EXPR_GREATER:
        case EXPR_GREATER_EQUAL: {
            expr_codegen(e->left);
            expr_codegen(e->right);

            char cmp_op[4] = {0};
            if(e->kind == EXPR_LESS)          strcpy(cmp_op, "jge");
            if(e->kind == EXPR_LESS_EQUAL)    strcpy(cmp_op, "jg");
            if(e->kind == EXPR_GREATER)       strcpy(cmp_op, "jle");
            if(e->kind == EXPR_GREATER_EQUAL) strcpy(cmp_op, "jl");

            char* fail = label_name(label_create());
            char* done = label_name(label_create());

            fprintf(fp, "cmpq %s, %s\n", scratch_name(e->right->reg), scratch_name(e->left->reg));
            fprintf(fp, "%s %s\n", cmp_op, fail);
            fprintf(fp, "movq $1, %s\n", scratch_name(e->left->reg));
            fprintf(fp, "jmp %s\n", done);
            fprintf(fp, "%s:\n", fail);
            fprintf(fp, "movq $0, %s\n", scratch_name(e->left->reg));
            fprintf(fp, "%s:\n", done);

            e->reg = e->left->reg;
            scratch_free(e->right->reg);
            free(fail);
            free(done);
            }
            break;
        case EXPR_EQUAL:
        case EXPR_NOT_EQUAL: {
            expr_codegen(e->left);
            expr_codegen(e->right);

            if(e->left->type->kind == TYPE_STRING) {
                 // string_compare returns 1 if equal (%r10/%r11 are caller-saved)
                 fprintf(fp, "pushq %%r10\npushq %%r11\n");
                 fprintf(fp, "movq %s, %%rdi\n", scratch_name(e->left->reg));
                 fprintf(fp, "movq %s, %%rsi\n", scratch_name(e->right->reg));
                 fprintf(fp, "call string_compare\n");
                 fprintf(fp, "popq %%r11\npopq %%r10\ncmpl $1, %%eax\n");
            } else {
                fprintf(fp, "cmpq %s, %s\n", scratch_name(e->left->reg),
                                        scratch_name(e->right->reg));
            }

            char* fail = label_name(label_create());
            char* done = label_name(label_create());

            fprintf(fp, "%s %s\n", e->kind == EXPR_EQUAL ? "jne" : "je", fail);
            fprintf(fp, "movq $1, %s\n", scratch_name(e->right->reg));
            fprintf(fp, "jmp %s\n", done);
            fprintf(fp, "%s:\n", fail);
            fprintf(fp, "movq $0, %s\n", scratch_name(e->right->reg));
            fprintf(fp, "%s:\n", done);

            e->reg = e->right->reg;
            scratch_free(e->left->reg);
            free(fail);
            free(done);
            }
            break;
        case EXPR_AND:
        case EXPR_OR: {
            // short-circuit: skip the right side when the left decides (false && ..., true || ...)
            char* done = label_name(label_create());
            const char* decided = e->kind == EXPR_AND ? "0" : "1";

            expr_codegen(e->left);
            const char* res = scratch_name(e->left->reg);
            fprintf(fp, "cmpq $%s, %s\n", decided, res);
            fprintf(fp, "je %s\n", done);
            expr_codegen(e->right);
            fprintf(fp, "movq %s, %s\n", scratch_name(e->right->reg), res);
            scratch_free(e->right->reg);
            fprintf(fp, "%s:\n", done);

            e->reg = e->left->reg;
            free(done);
            }
            break;
        case EXPR_NOT: {
            expr_codegen(e->left);

            char* success = label_name(label_create());
            char* done = label_name(label_create());

            fprintf(fp, "cmpq $0, %s\n", scratch_name(e->left->reg));
            fprintf(fp, "je %s\n", success);
            fprintf(fp, "movq $0, %s\n", scratch_name(e->left->reg));
            fprintf(fp, "jmp %s\n", done);
            fprintf(fp, "%s:\n", success);
            fprintf(fp, "movq $1, %s\n", scratch_name(e->left->reg));
            fprintf(fp, "%s:\n", done);

            e->reg = e->left->reg;
            free(success);
            free(done);
            }
            break;
        case EXPR_CALL: {
            // Save caller-saved registers
            fprintf(fp, "pushq %%r10\n");
            fprintf(fp, "pushq %%r11\n");

            // evaluate arg i into slot i*8(%rsp) before loading arg registers (so a later arg,
            // e.g. a call or division, can't clobber an earlier one), then load registers and
            // move stack args down in order (0(%rsp), 8(%rsp), ...). area: multiple of 16 (alignment)
            int counts[2] = {0, 0}, area = 0, i = 0, stacked = 0;
            for (struct expr* a = e->right; a; a = a->right) area += 8;
            area = (area + 15) / 16 * 16;
            if (area) fprintf(fp, "subq $%d, %%rsp\n", area);
            for (struct expr* a = e->right; a; a = a->right, i++) {
                expr_codegen(a->left);
                fprintf(fp, "movq %s, %d(%%rsp)\n", scratch_name(a->left->reg), i * 8);
                scratch_free(a->left->reg);
            }
            i = 0;
            for (struct expr* a = e->right; a; a = a->right, i++) {
                const char* r = arg_register(a->left->type, counts);
                if (r) fprintf(fp, "movq %d(%%rsp), %s\n", i * 8, r);
                else fprintf(fp, "movq %d(%%rsp), %%rax\nmovq %%rax, %d(%%rsp)\n", i * 8, 8 * stacked++);
            }
            // variadic C functions (printf) read the vector register count from %al
            fprintf(fp, "movl $%d, %%eax\n", counts[1] < 8 ? counts[1] : 8);
            fprintf(fp, "call %s\n", e->left->name);
            if (area) fprintf(fp, "addq $%d, %%rsp\n", area);

            // Retrieve caller-saved registers
            fprintf(fp, "popq %%r11\n");
            fprintf(fp, "popq %%r10\n");

            // result: %xmm0 (doubles), %rax (others), none (-1, void)
            struct type* ret = e->left->symbol->type->subtype;
            e->reg = ret->kind == TYPE_VOID ? -1 : scratch_alloc();
            if (e->reg >= 0)
                fprintf(fp, "movq %s, %s\n", ret->kind == TYPE_DOUBLE ? "%xmm0" : "%rax", scratch_name(e->reg));
            }
            break;
        case EXPR_ARG:
            // TODO
            break;
        case EXPR_ARRAY_ACCESS:
            // a[i]: load the element
            array_address_codegen(e);
            fprintf(fp, "movq (%s), %s\n", scratch_name(e->reg), scratch_name(e->reg));
            break;
        case EXPR_HASH:
            // #a: length (stored just before element 0)
            expr_codegen(e->left);
            fprintf(fp, "movq -8(%s), %s\n", scratch_name(e->left->reg), scratch_name(e->left->reg));
            e->reg = e->left->reg;
            break;
        case EXPR_ARRAY_INIT:
        case EXPR_ARRAY_ITEM:
            // handled by array_decl_codegen (only valid in array declarations)
            break;
        case EXPR_GROUP:
            expr_codegen(e->left);
            e->reg = e->left->reg;
            break;
        case EXPR_INTEGER_LITERAL:
        case EXPR_BOOLEAN_LITERAL:
        case EXPR_CHAR_LITERAL:
            e->reg = scratch_alloc();
            fprintf(fp, "movq $%lld, %s\n", e->literal_value, scratch_name(e->reg));
            break;
        case EXPR_STRING_LITERAL: {
            e->reg = scratch_alloc();
            char* str = label_name(label_create());
            char* str_ptr = label_name(label_create());

            fprintf(fp, ".data\n");
            // string_literal already escaped
            fprintf(fp, "%s: .string %s\n", str, e->string_literal);
            fprintf(fp, "%s: .quad %s\n", str_ptr, str);
            fprintf(fp, ".text\n");
            fprintf(fp, "movq %s(%%rip), %s\n", str_ptr, scratch_name(e->reg));

            free(str);
            free(str_ptr);
            }
            break;
        case EXPR_DOUBLE_LITERAL: {
            // IEEE 754 bits (see double_codegen)
            union { double d; long long i; } x = {.d = e->double_literal};
            e->reg = scratch_alloc();
            fprintf(fp, "movabsq $%lld, %s\n", x.i, scratch_name(e->reg));
            }
            break;
    }
}


