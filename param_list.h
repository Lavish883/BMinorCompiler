
#ifndef PARAM_LIST_H
#define PARAM_LIST_H

#include "type.h"
#include <stdio.h>

struct expr;

struct param_list {
	char *name;
	struct type *type;
	struct symbol *symbol;
	struct param_list *next;
};

struct param_list * param_list_create( char *name, struct type *type, struct param_list *next );
void param_list_print( struct param_list *a, int indent );
void param_list_resolve(struct param_list* p_list, int which);
void param_list_fcall_compare(struct param_list* arg_p_list, struct symbol* fn_symbol);
void param_list_compare(struct param_list* decl_p_list, struct symbol* fn_symbol);

#endif
