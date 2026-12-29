/* What C has had since 1999, and Acorn's compiler doesn't know. */
#include <inttypes.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct point {
    int x, y;
    const char *name;
};

static const struct point points[] = {{.name = "a", .y = 2}, {1, 2, "b"}, [3] = {.x = 9}};
static jmp_buf place;

static int compare(const void *a, const void *b)
{
    const int x = *(const int *)a, y = *(const int *)b;

    return (x > y) - (x < y);
}

static int sum(int count, ...)
{
    va_list list;
    int total = 0;

    va_start(list, count);
    for (int i = 0; i < count; i++) {
        total += va_arg(list, int);
    }
    va_end(list);
    return total;
}

static struct point moved(struct point p, int by)
{
    p.x += by;
    p.y *= by;
    return p;
}

static void leave(int depth)
{
    if (depth == 0) {
        longjmp(place, 7);
    }
    leave(depth - 1);
}

static inline uint64_t mix(uint64_t v)
{
    v ^= v >> 33;
    v *= UINT64_C(0xff51afd7ed558ccd);
    return v ^ v >> 29;
}

int main(int argc, char *argv[])
{
    int numbers[] = {5, -3, 99, 0, 12, -40, 7};
    const int count = sizeof numbers / sizeof *numbers;
    char text[64];

    qsort(numbers, count, sizeof *numbers, compare);
    for (int i = 0; i < count; i++) {
        printf("%d%s", numbers[i], i + 1 < count ? " " : "\n");
    }
    printf("%d %d %s %d\n", points[0].y, points[1].x, points[1].name, points[3].x);
    printf("%d\n", sum(4, 1, 20, 300, 4000));
    const struct point far = moved((struct point){3, 4, "far"}, 10);
    printf("%d %d %s\n", far.x, far.y, far.name);
    printf("%" PRIu64 " %" PRIx64 "\n", mix(12345), mix(UINT64_MAX));
    printf("%lld %lld %llu\n", -1000000000007LL / 13, -1000000000007LL % 13, 1ULL << 63);
    printf("%.10g %e %.3f\n", 1.0 / 3, 12345.678, 2.5e-3);
    snprintf(text, 8, "%s-%05d", "abc", 42);
    puts(text);
    printf("%ld %lu %g\n", strtol("-0x1F", 0, 16), strtoul("777", 0, 8), strtod("1.5e3xyz", 0));
    const bool is_true = argc;
    printf("%d %zu %s\n", is_true, strlen(strstr("hello there", "the")), argv[argc] ? "?" : "end");
    volatile int kept = 3;
    const int result = setjmp(place);
    if (result == 0) {
        kept = 4;
        leave(20);
    }
    printf("%d %d\n", result, kept);
    int64_t big = INT64_MIN;
    printf("%" PRId64 " %d %f\n", big, (int)(big >> 60), (double)(big / 3));
    return 0;
}
