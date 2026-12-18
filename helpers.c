#include <stdio.h>
#include "helpers.h"
#include "type.h"

void indent(int level) {
	for (int i = 0; i < level; i++) {
		printf("    ");
	}
}

const char* arg_register(struct type* t, int counts[2]) {
	static const char* regs[2][8] = {{"%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"},
	                                 {"%xmm0", "%xmm1", "%xmm2", "%xmm3", "%xmm4", "%xmm5", "%xmm6", "%xmm7"}};
	int dbl = t->kind == TYPE_DOUBLE;
	int i = counts[dbl]++;
	return i < (dbl ? 8 : 6) ? regs[dbl][i] : NULL;
}
