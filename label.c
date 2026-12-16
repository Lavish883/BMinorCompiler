#include <stdio.h>
#include <stdlib.h>
#include "label.h"

// Fixed size label makes for simple implementation
// Using a size of 10 gives us 7 digits for label number
// which allows for 10 million labels: .L0 - .L9999999
#define LABEL_SIZE 10

// Returns a new label number
int label_create(void) {
    static int label_num = 0;
    return label_num++;
}

// Returns the text of a label
const char* label_name(int label) {
    char* name = malloc(sizeof(char) * LABEL_SIZE);
    if(!name) return NULL;

    snprintf(name, LABEL_SIZE, ".L%d", label);
    return name;
}
