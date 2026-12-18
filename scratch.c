#include <stdio.h>
#include <stdlib.h>
#include "scratch.h"
#include "stdbool.h"

#define SCRATCH_COUNT 7

struct {
    char* name;
    bool in_use;
} scratch[SCRATCH_COUNT] = {
    {"%rbx", false},
    {"%r10", false},
    {"%r11", false},
    {"%r12", false},
    {"%r13", false},
    {"%r14", false},
    {"%r15", false},
};

// Reserves a free scratch register and returns its number
int scratch_alloc() {
    for(int i = 0; i < SCRATCH_COUNT; i++) {
        if(!scratch[i].in_use) {
            scratch[i].in_use = true;
            return i;
        }
    }

    fprintf(stderr, "Error: All scratch registers are taken\n");
    exit(-1);
}

// Makes register r available again
void scratch_free(int r) {
    if(r < 0 || r >= SCRATCH_COUNT) return;

    scratch[r].in_use = false;
}

// Returns the name of register r
const char* scratch_name(int r) {
    if(r < 0 || r >= SCRATCH_COUNT) return NULL;

    return scratch[r].name;
}
