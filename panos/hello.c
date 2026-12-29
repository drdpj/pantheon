/* A window with some text, which says where the pointer is. */
#include "window-h"

main()
{
    struct window_event event;
    char text[40];
    int w;

    w = window_open("Hello", 320, 120, WINDOW_CAN_CLOSE);
    if (w < 0) {
        printf("There is no room for a window\n");
        exit(1);
    }
    event.kind = 0;
    sprintf(text, "Hello from Panos");
    while (event.kind != WINDOW_CLOSING) {
        if (event.kind == WINDOW_POINTER)
            sprintf(text, "The pointer is at %d, %d", event.x, event.y);
        if (event.kind == WINDOW_KEY && event.is_down && event.character > ' ')
            sprintf(text, "You typed %c", event.character);
        window_block(w, 0, 0, 320, 120, 0xFFFFFF);
        window_text(w, 16, 16, text, 0x203080);
        window_changed(w);
        window_next_event(&event, 1000);
    }
}
