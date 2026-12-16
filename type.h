#ifndef TYPE_H
#define TYPE_H

#include "param_list.h"
#include <stdbool.h>
#include <string.h>

typedef enum {
	TYPE_VOID,
	TYPE_BOOLEAN,
	TYPE_CHARACTER,
	TYPE_INTEGER,
	TYPE_STRING,
	TYPE_ARRAY,
	TYPE_FUNCTION,
	TYPE_AUTO,
	TYPE_CARRAY,
	TYPE_DOUBLE
} type_t;

extern char* type_to_str_mapping[];

struct type {
	type_t kind;
	struct param_list *params;
	struct type *subtype;
	long long array_size;
	bool size_defined;
};

struct type * type_create( type_t kind, struct type *subtype, struct param_list *params, long long array_size, bool size_defined);
void          type_print( struct type *t, int indent );
void type_resolve(struct type *t);
struct type *type_copy(struct type *t);
void type_delete(struct type *t);
bool type_is_atomic(struct type *t);
bool type_equals(struct type *a, struct type *b);
void type_coerce_array(struct type *declared, struct type *init);
struct type* type_copy(struct type *t);
void type_delete(struct type *t);

#endif
