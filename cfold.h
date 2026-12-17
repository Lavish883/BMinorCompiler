#ifndef CFOLD_H
#define CFOLD_H

#include <stdbool.h>
#include "decl.h"
#include "expr.h"
#include "stmt.h"

// Simplifies expressions, like 2 + 3 to 5. Returns true if something changed.
bool decl_cfold(struct decl* d);
bool stmt_cfold(struct stmt* s);
bool expr_cfold(struct expr* e);

#endif
