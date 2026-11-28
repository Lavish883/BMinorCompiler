#include "stack.h"
#include <stdio.h>
#include <stdlib.h>

struct stack* stack_create() {
    struct stack* stk = (struct stack*)malloc(sizeof(struct stack));
    if (stk == NULL) {
        printf("failed to malloc a stack");
        exit(1);
    }
    stk->capacity = 100;
    stk->top = -1;
    void** arr = (void**)malloc(sizeof(void*) * 100);
    if (arr == NULL) {
        printf("failed to malloc stack array");
        free(stk);
        exit(1);
    }
    stk->items = arr;
    return stk;
}

void stack_push(struct stack* stk, void* item) {
    if (stk->top + 1 >= stk->capacity) {
        void** new_arr = realloc(stk->items, sizeof(void*) * (stk->capacity + 10));
        if (new_arr == NULL) {
            printf("Reallocation failed");
            exit(1);
        }
        stk->items = new_arr;
        stk->capacity = stk->capacity + 10;
    }
    stk->items[++stk->top] = item;
}

void* stack_pop(struct stack* stk) {
    if (stk->top < 0) return NULL;
    void* elem = stk->items[stk->top--];
    return elem;
}

int stack_size(struct stack* stk) { return (int)(stk->top + 1); }
// # of items on stack

void* stack_item(struct stack* stk, int position) {
    if (position > stk->top) {
        printf("Stack indexing error.");
        return NULL;
    }
    return stk->items[position];
}
