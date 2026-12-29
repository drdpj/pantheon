/* What the library wants from the system, where that has it in another form. */
#include <stdlib.h>

/* Whether infinities and NaNs work. On the 32016 a program must ask for that, and pay for it. */
int _ieee = 1;

/* How much memory malloc should leave to Panos. The system looks after that itself. */
long _panosreserve;

/* The system's own do what C99 says. The headers have other names for these, as Acorn's don't. */

void system_free(void *) __asm__("free");
void *system_realloc(void *, size_t) __asm__("realloc");

void free(void *block)
{
    system_free(block);
}

void *realloc(void *old, size_t size)
{
    return system_realloc(old, size);
}
