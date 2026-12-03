#ifndef PROMPT_DIALOG_H__
#define PROMPT_DIALOG_H__

// prompt --dialog: a question with a message and two options drawn as the
// dialog box of the other confirmations (theme/render/dialog.h), not as a
// list on a whole page. Opt-in: what A and B return must stay what the
// caller expects, and only some two-option questions have a safe mapping
// (see prompt_dialogCode).

#include <stdbool.h>

// The dialog is used only for what it can show: a message, exactly two
// options (A's word, then B's), no notes (-i) and B allowed (no -r). Any
// other question stays a list, as without --dialog.
static inline bool prompt_useDialog(bool asked, int options, bool has_message,
                                    bool has_info, bool required)
{
    return asked && options == 2 && has_message && !has_info && !required;
}

// The exit code of the dialog's keys, as the list returns them:
// A is the first option (index 0, the list's selection when it opens),
// B is -1 (exit 255), as B on the list. The second option is B's word on
// the button: never returned as 1, so --dialog suits only callers where
// the second option means the same as B (Scraper: "Start" "Cancel").
static inline int prompt_dialogCode(bool a_pressed)
{
    return a_pressed ? 0 : -1;
}

#endif // PROMPT_DIALOG_H__
