/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef EASTER_SELECT_START_H
#define EASTER_SELECT_START_H
/* SELECT+START leaves the game, in either order (robcodedev). SELECT alone
 * turns the music off or on when it is let go, not when pressed, so that
 * pressing it on the way to SELECT+START leaves the music as it was. */
#include <stdbool.h>
#include <stddef.h>

typedef enum { SS_NONE, SS_QUIT, SS_MUSIC } SelectStartAction;

typedef struct {
    bool select_down, start_down;
    bool combo; /* SELECT+START happened: nothing more until both are up */
} SelectStart;

/* One SELECT or START press (down) or release (!down). SS_NONE on START
 * pressed alone: it keeps its own use (the menu). */
static inline SelectStartAction selectStart_key(SelectStart *s, bool is_select, bool down)
{
    if (s == NULL)
        return SS_NONE;
    SelectStartAction act = SS_NONE;
    if (down) {
        if (is_select)
            s->select_down = true;
        else
            s->start_down = true;
        if (s->select_down && s->start_down && !s->combo) {
            s->combo = true;
            act = SS_QUIT;
        }
    }
    else {
        if (is_select) {
            if (s->select_down && !s->combo)
                act = SS_MUSIC;
            s->select_down = false;
        }
        else {
            s->start_down = false;
        }
        if (!s->select_down && !s->start_down)
            s->combo = false;
    }
    return act;
}

#endif
