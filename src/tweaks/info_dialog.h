#ifndef TWEAKS_INFO_DIALOG_H__
#define TWEAKS_INFO_DIALOG_H__

#include "system/keymap_sw.h"
#include "theme/render/dialog.h"
#include "theme/sound.h"

#include "./appstate.h"

// An info note until A, B or SELECT; with_button: A's button drawn under
// it (theme_renderDialogNote).
static void _infoDialog(const char *title, const char *message, bool with_button)
{
    bool confirm_quit = false;
    SDLKey changed_key = SDLK_UNKNOWN;

    keys_enabled = false;

    if (with_button)
        theme_renderDialogNote(screen, title, message, NULL);
    else
        theme_renderDialogWrapped(screen, title, message);
    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);

    while (!confirm_quit) {
        if (updateKeystate(keystate, &confirm_quit, true, &changed_key)) {
            if ((changed_key == SW_BTN_A || changed_key == SW_BTN_B || changed_key == SW_BTN_SELECT) && keystate[changed_key] == PRESSED) {
                confirm_quit = true;
                sound_change();
            }
        }
        SDL_Delay(15); // wait for input without spinning
    }

    keys_enabled = true;
    all_changed = true;
}

void __showInfoDialog(const char *title, const char *message)
{
    _infoDialog(title, message, false);
}

// The note with A's button under it, as the other dialogs' buttons.
void __showInfoDialogButton(const char *title, const char *message)
{
    _infoDialog(title, message, true);
}

void showInfoDialog(List *list)
{
    ListItem *item = list_currentItem(list);
    __showInfoDialog(item->label, item->info_note);
}

#endif // TWEAKS_INFO_DIALOG_H__
