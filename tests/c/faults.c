/* What pcc for x86 got wrong before pcc/patches. compare.py runs this, with testio.h to write. */
#include "testio.h"

struct point {
    int x, y, z;
};

static int calls;

static int count(int n)
{
    calls += n;
    return calls;
}

static struct point move(struct point p, int by)
{
    p.x += count(by);
    p.y -= by;
    return p;
}

/* Each call took 4 bytes too many from the stack. */
static int walk(int n)
{
    struct point p = {1, 2, 3};
    int sum = 0;

    for (int i = 0; i < n; i++) {
        p = move(p, i);
        sum += p.x - p.y + p.z;
    }
    return sum;
}

static double number(int n)
{
    calls++;
    return n + 0.5;
}

static float small(int n)
{
    return n * 0.25f;
}

static int weigh(double a, float b, double c, int d)
{
    return (int)(a * 1000 + b * 100 + c * 10 + d);
}

/* A division became one without a sign. */
static unsigned halves(int v, unsigned u)
{
    return (v / 128 ^ u) + (v % 16);
}

/* There weren't enough registers for these. */
static unsigned long long wide(unsigned long long a, unsigned b, long long c)
{
    b ^= (b & 7) * (a / 3);
    a += (a / (b | 1)) * (b / 5 + a % 7);
    return a << ((c - b) & 7) >> ((c / 9 | b) & 7);
}

static unsigned char narrow(int x, short a, signed char b)
{
    return (unsigned char)(x | 1) >> ((a - b) / 5 & 7);
}

/* What was shifted, or its count, was written over while the other was found. */
static long long numbers[8] = {80, 77, 111, 118, 47, 4, 77, 16};

static int both_wide(long long a, unsigned long long at)
{
    return 3 | (int)((a * -143287643) >> (numbers[at & 7] & 7));
}

static int same_register(int a, signed char b, int c, int d)
{
    return (unsigned char)((b / d + (a - 3)) << (c % d & 7));
}

/* Each of these was the opposite of what it says. */
static int opposites(int a, int b)
{
    int found = ((a == b) != 1) + 2 * ((a != b) == 0);

    if ((a != b) == 0) {
        found += 4;
    }
    return found;
}

/* These divisions have no sign, though what is divided does. */
static unsigned shifted(int v, unsigned by)
{
    return (v << 0) / by;
}

static unsigned constant(void)
{
    return -32768 / 6u;
}

int main(void)
{
    for (int i = -3; i < 4; i++) {
        const unsigned long long w = wide(i * 1000000007LL, i, i * 77);

        show("halves", halves(i * 100, i));
        show("wide", (int)w);
        show("high", (int)(w >> 32));
        show("narrow", narrow(i * 37, i * 21, i));
        show("weigh", weigh(number(i), small(i), number(i + 1), count(i)));
        show("sum", (int)(1000 * (number(1) - number(i) * number(3) / small(5))));
        show("both_wide", both_wide(i * 53051414LL, i));
        show("same_register", same_register(i, i * 20, i + 4, 4));
        show("opposites", opposites(i, 1));
        show("shifted", shifted(i, 7));
        struct point p = move((struct point){i, 2, 3}, 4);
        show("both", (int)(number(p.x) + small(p.y)));
    }
    show("walk", walk(200));
    show("constant", constant());
    return 0;
}
