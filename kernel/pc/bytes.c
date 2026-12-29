/* Copying and clearing memory, a word at a time as far as that goes. */
#include "../kernel.h"

void copy_bytes(void *to, const void *from, uint32_t length)
{
    uint32_t words = length / 4;
    uint32_t rest = length % 4;

    __asm__ volatile("rep movsl" : "+D"(to), "+S"(from), "+c"(words) : : "memory");
    __asm__ volatile("rep movsb" : "+D"(to), "+S"(from), "+c"(rest) : : "memory");
}

void clear_bytes(void *to, uint32_t length)
{
    uint32_t words = length / 4;
    uint32_t rest = length % 4;

    __asm__ volatile("rep stosl" : "+D"(to), "+c"(words) : "a"(0) : "memory");
    __asm__ volatile("rep stosb" : "+D"(to), "+c"(rest) : "a"(0) : "memory");
}
