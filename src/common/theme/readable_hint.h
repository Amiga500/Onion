#ifndef THEME_READABLE_HINT_H__
#define THEME_READABLE_HINT_H__

// Text that must be read in the hint font: the dialog's buttons, the
// lengths on Kids Mode's video cards, the GameSwitcher's hardcore note. A
// theme can make the hint font tiny to hide its footer words when its footer
// picture already has them (NanoSwitch: size 1), and that text was gone
// too (Amiga500). Below HINT_READABLE_MIN_SIZE the hint font file is used
// at HINT_READABLE_FALLBACK_SIZE; 0: the theme's own size is fine. Above
// HINT_READABLE_MAX_SIZE too: hint 36-40 (Hippo Stock, Oransje, GBMini,
// RetroRama) made the words taller than the dialog's buttons and the
// GameSwitcher's note wider than the screen.

#define HINT_READABLE_MIN_SIZE 12
#define HINT_READABLE_MAX_SIZE 28
#define HINT_READABLE_FALLBACK_SIZE 20

static inline int hint_readableSize(int hint_size)
{
    return hint_size < HINT_READABLE_MIN_SIZE || hint_size > HINT_READABLE_MAX_SIZE
               ? HINT_READABLE_FALLBACK_SIZE
               : 0;
}

#endif // THEME_READABLE_HINT_H__
