#ifndef THEME_SWITCHER_SYSTEM_PICTURES_H__
#define THEME_SWITCHER_SYSTEM_PICTURES_H__

#include <stdio.h>

#include "theme/image_path.h"
#include "utils/file.h"

#ifndef SYSTEM_SKIN_DIR
#define SYSTEM_SKIN_DIR "/mnt/SDCARD/miyoo/app/skin"
#endif

// The pictures the menu reads from its own skin folder only: the user's
// (theme overrides), or the theme's, or the menu's own put back.
void installNonDynamicElement(const char *theme_path, const char *image_name)
{
    char override_image_path[256], theme_image_path[256],
        system_image_path[256], system_image_backup[256];

    sprintf(override_image_path, "%s/skin/%s.png", THEME_OVERRIDES, image_name);
    sprintf(theme_image_path, "%sskin/%s.png", theme_path, image_name);
    sprintf(system_image_path, SYSTEM_SKIN_DIR "/%s.png", image_name);
    sprintf(system_image_backup, SYSTEM_SKIN_DIR "/%s_back.png", image_name);

    // backup system skin
    if (!exists(system_image_backup))
        file_copy(system_image_path, system_image_backup);

    if (exists(override_image_path)) {
        // apply override image
        file_copy(override_image_path, system_image_path);
    }
    else if (exists(theme_image_path)) {
        // apply theme image
        file_copy(theme_image_path, system_image_path);
    }
    else {
        // restore system skin
        file_copy(system_image_backup, system_image_path);
        remove(system_image_backup);
    }
}

#endif // THEME_SWITCHER_SYSTEM_PICTURES_H__
