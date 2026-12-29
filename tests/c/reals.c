/* Real numbers: conversions between every pair of types, comparisons and arithmetic, with values at
   the edges. compare_arm.py runs this. The x87 would round some of it in another way. */
#include "testio.h"

union bits {
    double d;
    float f;
    unsigned w[2];
};

static const double values[] = {
    0.0,   -0.0,   0.5,          -0.5,          1.0,           -1.0,         1.5,
    2.5,   -2.5,   0.1,          100.7,         -100.7,        127.0,        255.0,
    256.0, -128.5, 32767.9,      65535.5,       -32768.0,      16777216.0,   16777217.0,
    1e9,   -1e9,   2147483647.0, -2147483648.0, 1e-300,        3.0000000001, 1.0 / 3,
    4e9,   1e15,   -1e15,        9e18,          -9e18,         1e19,         1.8e19,
    1e300, 2e-20,  -7.25,        0.99999999999, 4294967295.75, 4294967296.5, 1234567.875,
};
static const long long wholes[] = {
    0,
    1,
    -1,
    2147483647,
    -2147483647 - 1,
    4294967295LL,
    4294967296LL,
    9007199254740993LL,
    -9007199254740993LL,
    -9223372036854773761LL,
    -9223372036854774783LL,
    -1025,
    -3071,
    9223372036854775807LL,
    -9223372036854775807LL - 1,
    1234567890123456789LL,
};

static void show_double(const char *name, double d)
{
    union bits u;

    u.d = d;
    show(name, (int)u.w[1]);
    show(name, (int)u.w[0]);
}

static void show_float(const char *name, float f)
{
    union bits u;

    u.f = f;
    show(name, (int)u.w[0]);
}

/* Only what C says something about: a number that doesn't fit could become anything. */
static void to_whole(double d)
{
    if (d > -129 && d < 128) {
        show("signed char", (signed char)d);
    }
    if (d > -1 && d < 256) {
        show("unsigned char", (unsigned char)d);
    }
    if (d > -32769 && d < 32768) {
        show("short", (short)d);
    }
    if (d > -2147483649.0 && d < 2147483648.0) {
        show("int", (int)d);
        show("int from float", (float)d < 2147483648.0f ? (int)(float)d : 0);
    }
    if (d > -1 && d < 4294967296.0) {
        show("unsigned", (int)(unsigned)d);
    }
    if (d > -9.2e18 && d < 9.2e18) {
        const long long v = (long long)d;

        show("long long", (int)v);
        show("long long", (int)(v >> 32));
    }
    if (d > -1 && d < 1.84e19) {
        const unsigned long long v = (unsigned long long)d;

        show("unsigned long long", (int)v);
        show("unsigned long long", (int)(v >> 32));
    }
}

static void from_whole(long long v)
{
    show_double("from long long", (double)v);
    show_double("from unsigned long long", (double)(unsigned long long)v);
    show_double("from int", (double)(int)v);
    show_double("from unsigned", (double)(unsigned)v);
    show_double("from short", (double)(short)v);
    show_float("float from int", (float)(int)v);
    show_float("float from unsigned", (float)(unsigned)v);
}

static int compare(double a, double b)
{
    int found = 0;

    found += a < b ? 1 : 0;
    found += a <= b ? 2 : 0;
    found += a > b ? 4 : 0;
    found += a >= b ? 8 : 0;
    found += a == b ? 16 : 0;
    found += a != b ? 32 : 0;
    found += !(a < b) ? 64 : 0;
    found += a ? 128 : 0;
    return found;
}

static double mixed(double a, float b, int c, double d)
{
    return (a - b) * c + (d + 1) / (a * a + 1) - (b - a * (c - d));
}

int main(void)
{
    const int count = sizeof values / sizeof values[0];
    double nan = values[0];

    nan = (values[35] * values[35] - values[35] * values[35]) * nan;
    for (int i = 0; i < count; i++) {
        const double a = values[i], b = values[(i * 7 + 3) % count];
        double sum = a;
        float small = (float)a;

        to_whole(a);
        show("compare", compare(a, b));
        show("compare", compare(a, a));
        show("nan", compare(nan, a) * 256 + compare(a, nan));
        show_double("mixed", mixed(a, (float)b, i, b));
        show_double("negative", -a);
        sum += b;
        sum *= 3;
        sum /= 7;
        small += b;
        small *= 1.1f;
        show_double("sum", sum);
        show_float("small", small);
    }
    for (int i = 0; i < (int)(sizeof wholes / sizeof wholes[0]); i++) {
        from_whole(wholes[i]);
    }
    return 0;
}
