/* Exercise the exact rescan menu invalidation helper without scan timing races.
 * Link only the referenced helper and state (function/data section GC). */
#define main redamp_player_main
#include "../main.c"
#undef main
#include <assert.h>
int main(void)
{
    collection_return=SCR_LIBRARY;
    screen=SCR_HELP;help_return=SCR_COLLECTION_MENU;
    invalidate_library_actions();
    assert(screen==SCR_HELP&&help_return==SCR_LIBRARY);
    screen=SCR_COLLECTION_MENU;invalidate_library_actions();assert(screen==SCR_LIBRARY);
    screen=SCR_COLLECTION_PICK;invalidate_library_actions();assert(screen==SCR_LIBRARY);
    screen=SCR_REPLACE;invalidate_library_actions();assert(screen==SCR_LIBRARY);
    screen=SCR_HELP;help_return=SCR_SETTINGS;
    invalidate_library_actions();assert(screen==SCR_HELP&&help_return==SCR_SETTINGS);
    collection_return=SCR_PLAYLIST;help_return=SCR_COLLECTION_MENU;
    invalidate_library_actions();assert(screen==SCR_HELP&&help_return==SCR_COLLECTION_MENU);
    screen=SCR_COLLECTION_MENU;invalidate_library_actions();assert(screen==SCR_COLLECTION_MENU);
    puts("PASS library rescan invalidates old Options, including behind Help; unrelated menus preserved");
    return 0;
}
