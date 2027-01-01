#ifndef TWEAKS_EFFECTS_MENU_H__
#define TWEAKS_EFFECTS_MENU_H__

// Look > Effects and sounds, and its Screen saver page (effects.h). Each
// row is written at once, and read again when its page is opened.

#include "./effects.h"

#define EFFECTS_FOLDER_ROW EFFECTS_COUNT // the action_id of "Pictures from"

void menu_screenSaver(void *_);
void action_setEffect(void *pt);

static int effects_now[EFFECTS_COUNT];
static char effects_folder[STR_MAX];
static char effects_folder_own[STR_MAX]; // written by hand: a choice of its own
static int effects_row_choices[EFFECTS_COUNT][EFFECTS_CHOICES_MAX];

static void effects_setItem(ListItem *item)
{
    int option = item->action_id;
    if (option == EFFECTS_FOLDER_ROW) {
        item->value_max = EFFECTS_FOLDERS - 1 + (effects_folder_own[0] ? 1 : 0);
        item->value = item->value_max;
        for (int i = 0; i < EFFECTS_FOLDERS; i++)
            if (strcmp(effects_folder, effects_folders[i]) == 0)
                item->value = i;
    }
    else if (item->item_type == TOGGLE) {
        item->value = effects_now[option];
    }
    else {
        int *choices = effects_row_choices[option];
        int count = effects_choices(option, effects_now[option], choices);
        item->value_max = count - 1;
        for (int i = 0; i < count; i++)
            if (choices[i] == effects_now[option])
                item->value = i;
    }
    item->disabled = !effects_inUse(option == EFFECTS_FOLDER_ROW ? EFFECTS_INTERVAL : option,
                                    effects_now);
}

static void effects_formatter(void *pt, char *out_label)
{
    ListItem *item = (ListItem *)pt;
    if (item->action_id != EFFECTS_FOLDER_ROW)
        effects_label(item->action_id, effects_row_choices[item->action_id][item->value], out_label, STR_MAX);
    else if (item->value < EFFECTS_FOLDERS)
        snprintf(out_label, STR_MAX, "%s%s", effects_folder_names[item->value], item->value == 0 ? " (default)" : "");
    else {
        const char *name = strrchr(effects_folder_own, '/');
        snprintf(out_label, STR_MAX, "%s", name != NULL && name[1] ? name + 1 : effects_folder_own);
    }
}

static void effects_secondsNote(ListItem *item)
{
    if (effects_neverSeen(effects_now[EFFECTS_SECONDS], settings.sleep_timer))
        snprintf(item->info_note, STR_MAX,
                 "Too late: the console sleeps after\n"
                 "%d minute%s without a key (Settings >\n"
                 "Sleep timer, in the main menu).",
                 settings.sleep_timer, settings.sleep_timer == 1 ? "" : "s");
    else
        strcpy(item->info_note, "How long without a key before it starts.\n"
                                "It has to be less than the sleep timer.");
}

// What the row that opens the Screen saver page says
static void effects_saverDescription(char *out)
{
    if (!effects_now[EFFECTS_SAVER_ON]) {
        strcpy(out, "Off");
        return;
    }
    char time[STR_MAX / 2];
    effects_time(effects_now[EFFECTS_SECONDS], time, sizeof(time));
    snprintf(out, STR_MAX, "After %s", time);
}

// The rows of both pages as the file has them
static void effects_refresh(void)
{
    effects_load(effects_now, effects_folder, sizeof(effects_folder));
    bool known = false;
    for (int i = 0; i < EFFECTS_FOLDERS; i++)
        known = known || strcmp(effects_folder, effects_folders[i]) == 0;
    if (!known) // it stays among the choices while the page is open
        strcpy(effects_folder_own, effects_folder);

    List *pages[] = {&_menu_effects, &_menu_screen_saver};
    for (int p = 0; p < 2; p++) {
        if (!pages[p]->_created)
            continue;
        for (int i = 0; i < pages[p]->item_count; i++) {
            ListItem *item = &pages[p]->items[i];
            if (item->action == menu_screenSaver)
                effects_saverDescription(item->description);
            else if (item->action == action_setEffect)
                effects_setItem(item);
            if (p == 1 && item->action_id == EFFECTS_SECONDS)
                effects_secondsNote(item);
        }
    }
}

void action_setEffect(void *pt)
{
    ListItem *item = (ListItem *)pt;
    int option = item->action_id, result;
    if (option == EFFECTS_FOLDER_ROW) {
        const char *folder = item->value < EFFECTS_FOLDERS ? effects_folders[item->value] : effects_folder_own;
        result = effects_setFolder(folder);
        if (result == PREVIEWLOOK_SAVED && item->value < EFFECTS_FOLDERS)
            mkdirs(folder); // there to put pictures in
    }
    else
        result = effects_set(option, item->item_type == TOGGLE ? item->value : effects_row_choices[option][item->value]);
    effects_refresh();
    if (result != PREVIEWLOOK_SAVED)
        __showInfoDialogButton("Effects and sounds", result == PREVIEWLOOK_DAMAGED
                                                         ? "Not saved: effects.json in\n.tmp_update/config is not valid\nJSON. Fix or remove it."
                                                         : "Could not save the change:\nthe SD card could not be written.");
}

static void effects_add(List *list, int option, const char *label, const char *note)
{
    ListItem item = {.item_type = option < EFFECTS_SHOW ? TOGGLE : MULTIVALUE,
                     .action_id = option,
                     .value_formatter = option < EFFECTS_SHOW ? NULL : effects_formatter,
                     .action = action_setEffect};
    snprintf(item.label, STR_MAX, "%s", label);
    list_addItemWithInfoNote(list, item, note);
}

void menu_screenSaver(void *_)
{
    (void)_;
    if (!_menu_screen_saver._created) {
        _menu_screen_saver = list_createWithTitle(11, LIST_SMALL, "Screen saver");
        effects_add(&_menu_screen_saver, EFFECTS_SAVER_ON, "Screen saver",
                    "It starts by itself when no key is\n"
                    "pressed, in the menus and game lists.\n"
                    "The sleep timer goes on.");
        effects_add(&_menu_screen_saver, EFFECTS_SECONDS, "Start after", "");
        effects_add(&_menu_screen_saver, EFFECTS_SHOW, "Show",
                    "The theme's background without the menu,\n"
                    "the pictures of a folder, the cover of\n"
                    "the selected game moving on black, or\n"
                    "the picture shown at power on.");
        effects_add(&_menu_screen_saver, EFFECTS_CLOCK, "Clock",
                    "The time on the screen saver.");
        effects_add(&_menu_screen_saver, EFFECTS_CLOCK_PLACE, "Place of the clock",
                    "Moves around: another place every\n"
                    "minute.");
        effects_add(&_menu_screen_saver, EFFECTS_CLOCK_STYLE, "Look of the clock",
                    "In a rounded box in the theme's colors,\n"
                    "or only the time, in white.");
        effects_add(&_menu_screen_saver, EFFECTS_CLOCK_OPACITY, "Opacity of its box",
                    "0%: the picture is seen through the box.");
        effects_add(&_menu_screen_saver, EFFECTS_FOLDER_ROW, "Pictures from",
                    "My pictures is the folder Media/Pictures\n"
                    "on the SD card: PNG, JPEG or BMP.");
        effects_add(&_menu_screen_saver, EFFECTS_INTERVAL, "Time per picture",
                    "How long each picture stays.");
        effects_add(&_menu_screen_saver, EFFECTS_FADE, "Fade between pictures",
                    "How long a picture takes to become\n"
                    "the next one.");
        effects_add(&_menu_screen_saver, EFFECTS_SPEED, "Speed of the cover",
                    "How fast the cover moves.");
    }
    effects_refresh();
    menu_stack[++menu_level] = &_menu_screen_saver;
    header_changed = true;
}

void menu_effects(void *_)
{
    (void)_;
    if (!_menu_effects._created) {
        _menu_effects = list_createWithTitle(5, LIST_SMALL, "Effects and sounds");
        list_addItemWithInfoNote(&_menu_effects,
                                 (ListItem){
                                     .label = "Screen saver...",
                                     .action = menu_screenSaver},
                                 "After a while without a key the menu\n"
                                 "gives way to the theme's background,\n"
                                 "your pictures or a moving cover.");
        effects_add(&_menu_effects, EFFECTS_BACKGROUND, "Moving backgrounds",
                    "Snow, rain, stars and more, in themes\n"
                    "that have them. They use some battery.");
        effects_add(&_menu_effects, EFFECTS_SOUNDS, "Theme sound effects",
                    "Sounds for opening, going back and\n"
                    "starting, in themes that have them. The\n"
                    "sound of moving stays.");
        effects_add(&_menu_effects, EFFECTS_MUSIC, "Music for each section",
                    "In themes with more than one song.\n"
                    "Off: the same song everywhere.");
        list_addItemWithInfoNote(&_menu_effects,
                                 (ListItem){
                                     .label = "Mute background music",
                                     .item_type = TOGGLE,
                                     .value = settings.bgm_mute,
                                     .action = action_toggleBackgroundMusic},
                                 "Mute the theme's background music.");
    }
    effects_refresh();
    menu_stack[++menu_level] = &_menu_effects;
    header_changed = true;
}

#endif // TWEAKS_EFFECTS_MENU_H__
