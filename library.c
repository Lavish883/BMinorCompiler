/*
This is the standard library of functions for bminor, implemented in C.  
The print statement in bminor expects there to exist a function
for each type that can be printed.  So, the following bminor code:

x: int = 10;
b: boolean = true;
x: string = "hello";

print x, b, s;

Is effectively translated to the following C code:

print_integer(x);
print_boolean(b);
print_string(s);

And the following bminor code:

x = a ^ b;

Is effectively this C code:

x = integer_power(a,b);
*/

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

void print_integer( long x )
{
	printf("%ld",x);
}

void print_string( const char *s )
{
	printf("%s",s);
}

void print_boolean( int b )
{
	printf("%s",b?"true":"false");
}

void print_character( char c )
{
	printf("%c",c);
}

long integer_power( long x, long y )
{
	long result = 1;
	while(y>0) {
		result = result * x;
		y = y -1;
	}
	return result;
}

// Compare two strings
// return 0 on failure
// return 1 on success
int string_compare(char* a, char* b)
{
    if(!a && !b) return 1;
    if(!a && b || a && !b) return 0;

    int i = 0;
    while(a[i] != '\0' && b[i] != '\0' && a[i] == b[i])
        i++;

    // Check if loop stopped because both strings hit a null terminator
    // or if there was a character mismatch
    return a[i] == b[i];
}

// called by generated code on an out-of-bounds array index
void bminor_array_bounds_error(long index, long length)
{
	fflush(stdout);
	fprintf(stderr, "Error: array index %ld is out of bounds (array length %ld)\n", index, length);
	exit(1);
}

void print_double( double d )
{
	printf("%g",d);
}
