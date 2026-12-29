#ifndef REDAMP_ALBUM_ART_H
#define REDAMP_ALBUM_ART_H
#include "mini2d.h"
/* Bound decoded image memory on 64 MB devices. */
#define ALBUM_ART_INPUT_MAX (3u*1024u*1024u)
#define ALBUM_ART_DIM_MAX 2048
#define ALBUM_ART_PIXELS_MAX (1600u*1600u)
/* Returns a cached surface, owned by module (do not free). NULL if unavailable. */
m2d_surf *album_art_for_track(const char *path);
void album_art_clear(void);
/* Load artwork on a worker thread. ready() runs there when a result is waiting;
 * album_art_poll() collects it on the UI thread and returns 1 if a cover changed.
 * Without album_art_start(), artwork loads on the calling thread. */
void album_art_start(void (*ready)(void));
int album_art_poll(void);
void album_art_stop(void);
void album_art_clear_slot(int index);
void album_art_set_cache_dir(const char *dir);
/* Resolver supplies album artist/title and whether generic folder artwork is safe. */
typedef int (*album_art_resolver)(const char *path,char artist[160],char album[160]);
void album_art_set_resolver(album_art_resolver resolver);
m2d_surf *album_art_for_track_slot(const char *path,int slot);
m2d_surf *album_art_player(const char *path,int size);
int album_art_embedded_exists(const char *path);
#endif
