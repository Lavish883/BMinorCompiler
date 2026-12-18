#ifndef DEAD_BRANCH_ELIM_H
#define DEAD_BRANCH_ELIM_H

#include <stdbool.h>
#include "decl.h"
#include "expr.h"
#include "stmt.h"

// Removes branches that can never run, like if (true) A else B to A. Returns true if something changed.
bool decl_dead_branch_elim(struct decl* d);
bool stmt_dead_branch_elim(struct stmt* s);

#endif
