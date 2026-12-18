#ifndef HELPERS_H
#define HELPERS_H

#include <stdio.h>

extern FILE* fp; // Output file pointer for code generation

// macOS adds a _ to the name of every function, so main becomes _main
// https://developer.apple.com/library/archive/documentation/DeveloperTools/Conceptual/MachOTopics/1-Articles/executing_files.html
#ifdef __APPLE__
#define FUNCTION_PREFIX "_"
#else
#define FUNCTION_PREFIX ""
#endif

void indent(int level);

// System V ABI: register for the next argument of type t (NULL: on the stack).
// counts: arguments so far ([0] integer-like, [1] doubles)
struct type;
const char* arg_register(struct type* t, int counts[2]);

#endif