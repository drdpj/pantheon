/* A clock with hands, in a window of any size. */
#include "window-h"
#include "math-h"

#define PAPER 0xF4F0E0
#define INK 0x202020
#define SECOND_HAND 0xD02020

int w;

/* Draws a line outwards from the middle. "turn" goes from 0 to 1 all the way round, and the two
   lengths are parts of the clock's own size. */
hand(turn, from, to, thickness, colour)
double turn, from, to;
int thickness, colour;
{
    double angle, size;
    int x, y;

    x = window_width(w) / 2;
    y = window_height(w) / 2;
    size = x < y ? x : y;
    angle = turn * 2 * 3.14159265358979;
    window_line(w, x + (int) (sin(angle) * size * from), y - (int) (cos(angle) * size * from),
        x + (int) (sin(angle) * size * to), y - (int) (cos(angle) * size * to), thickness, colour);
}

draw(hour, minute, second)
int hour, minute, second;
{
    double minutes;
    int i;

    window_block(w, 0, 0, window_width(w), window_height(w), PAPER);
    for (i = 0; i < 12; i++)
        hand(i / 12.0, 0.85, 0.95, i % 3 == 0 ? 5 : 2, INK);
    minutes = minute + second / 60.0;
    hand((hour % 12 + minutes / 60.0) / 12.0, 0.0, 0.5, 7, INK);
    hand(minutes / 60.0, 0.0, 0.75, 4, INK);
    hand(second / 60.0, 0.0, 0.8, 1, SECOND_HAND);
    window_changed(w);
}

main()
{
    struct window_event event;
    int hour, minute, second, last;

    w = window_open("Clock", 240, 240, WINDOW_CAN_RESIZE + WINDOW_CAN_CLOSE);
    if (w < 0)
        exit(1);
    event.kind = 0;
    last = -1;
    while (event.kind != WINDOW_CLOSING) {
        if (event.kind == WINDOW_SIZED) {
            window_accept_size(w, event.width, event.height);
            last = -1;
        }
        window_time(&hour, &minute, &second);
        if (second != last)
            draw(hour, minute, second);
        last = second;
        window_next_event(&event, 10);
    }
}
