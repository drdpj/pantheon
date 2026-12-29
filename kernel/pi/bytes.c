/* Copying and clearing memory, a word at a time where both pieces allow that. */
#include "../kernel.h"

static bool is_whole(uintptr_t address)
{
    return address % sizeof(uintptr_t) == 0;
}

void copy_bytes(void *to, const void *from, uint32_t length)
{
    const uint32_t size = sizeof(uintptr_t);
    uint8_t *bytes_to = to;
    const uint8_t *bytes_from = from;
    uint32_t done = 0;

    if (is_whole((uintptr_t)to | (uintptr_t)from)) {
        for (; done + size <= length; done += size) {
            *(uintptr_t *)(void *)(bytes_to + done) =
                *(const uintptr_t *)(const void *)(bytes_from + done);
        }
    }
    for (; done < length; done++) {
        bytes_to[done] = bytes_from[done];
    }
}

void clear_bytes(void *to, uint32_t length)
{
    const uint32_t size = sizeof(uintptr_t);
    uint8_t *bytes = to;
    uint32_t done = 0;

    if (is_whole((uintptr_t)to)) {
        for (; done + size <= length; done += size) {
            *(uintptr_t *)(void *)(bytes + done) = 0;
        }
    }
    for (; done < length; done++) {
        bytes[done] = 0;
    }
}
