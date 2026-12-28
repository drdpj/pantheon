/* Copying and clearing memory, a word at a time as far as that goes. */
#include "kernel.h"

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

/* The text has a zero byte at its end, or fills "size". The copy always has one. */
void copy_text(char *to, const char *from, uint32_t size)
{
    uint32_t length = 0;

    while (length < size - 1 && from[length]) {
        to[length] = from[length];
        length++;
    }
    clear_bytes(to + length, size - length);
}
