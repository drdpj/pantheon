/* Works out what keys type. window.c uses this for each event, and programs needn't. */
#ifndef KEYS_H
#define KEYS_H

#include "window.h"

/* Fills in the character and the modifiers, if the event is a key. */
void keys_complete(struct window_event *event);

#endif
