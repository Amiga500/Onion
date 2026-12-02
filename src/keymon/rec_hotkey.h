#ifndef KEYMON_REC_HOTKEY_H__
#define KEYMON_REC_HOTKEY_H__

#include <stdbool.h>
#include <stdint.h>

// The screen recorder's hotkey: MENU and A held together for
// REC_HOTKEY_HOLD_MS starts or stops the recording.
//
// keymon armed it only when A went down with MENU already down: pressed
// "together" with A a few milliseconds first, nothing happened however long
// they were held (robcodedev: "I have really hard using it"). Now either
// order arms it, when the second of the two goes down; it fires once per
// hold, and letting go of either ends the hold.

#define REC_HOTKEY_HOLD_MS 2000

typedef struct {
    bool menu, a;   // held now
    bool armed;     // both held, counting
    bool fired;     // this hold already started or stopped the recorder
    uint32_t since; // when both were down
} RecHotkey;

// MENU (is_menu) or A went down (pressed) or up; repeats are not passed.
static inline void recHotkey_key(RecHotkey *h, bool is_menu, bool pressed, uint32_t now)
{
    if (is_menu)
        h->menu = pressed;
    else
        h->a = pressed;
    if (!h->menu || !h->a) {
        h->armed = false;
        h->fired = false;
        return;
    }
    if (!h->armed && !h->fired) {
        h->armed = true;
        h->since = now;
    }
}

// True once, when both have been held long enough
static inline bool recHotkey_due(RecHotkey *h, uint32_t now)
{
    if (!h->armed || (uint32_t)(now - h->since) < REC_HOTKEY_HOLD_MS)
        return false;
    h->armed = false;
    h->fired = true;
    return true;
}

// Milliseconds keymon may wait before recHotkey_due() is true, 0 when it
// is already, -1 when no hold is counting. keymon's poll() waits no longer:
// held keys repeat, but a key keymon sends itself (L1 to quiet MainUI when
// A went down before MENU) stops the repeats, and with no event the hold
// was never checked (robcodedev: "only works like 50% of times").
static inline int recHotkey_wait_ms(const RecHotkey *h, uint32_t now)
{
    if (!h->armed)
        return -1;
    uint32_t held = now - h->since;
    return held >= REC_HOTKEY_HOLD_MS ? 0 : (int)(REC_HOTKEY_HOLD_MS - held);
}

#endif // KEYMON_REC_HOTKEY_H__
