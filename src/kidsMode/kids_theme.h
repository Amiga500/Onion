#ifndef KIDS_THEME_H__
#define KIDS_THEME_H__

// The battery and the time left with the theme's icon, font and size, as in
// the menu (Open MainUI's header_battery) and over a video (kidsplay_ui.inc):
// at Silky RedOnion's sizes they were too small beside other themes (found
// by Veuks). Loaded when first drawn: most pages of the carousel have none.

#include "kids_page.h"
#include "theme/config.h"
#include "theme/resources.h"

// A picture with its transparency, on the page
static void kt_draw(SDL_Surface *s, int x0, int y0)
{
    if (s == NULL)
        return;
    SDL_Surface *p = SDL_CreateRGBSurface(0, s->w, s->h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (p == NULL)
        return;
    const Uint32 flags = s->flags;
    if (s->format->Amask) // copied with its alpha, not blended
        SDL_SetAlpha(s, 0, SDL_ALPHA_TRANSPARENT);
    SDL_BlitSurface(s, NULL, p, NULL);
    if (s->format->Amask)
        SDL_SetAlpha(s, flags & SDL_SRCALPHA, SDL_ALPHA_OPAQUE);
    for (int y = 0; y < p->h; y++) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)p->pixels + y * p->pitch);
        for (int x = 0; x < p->w; x++)
            if (row[x] >> 24 && x0 + x >= 0 && x0 + x < CUI_W && y0 + y >= 0 && y0 + y < CUI_H)
                cui_blend(kp, x0 + x, y0 + y, row[x] & 0xFFFFFF, (row[x] >> 24) / 255.0f);
    }
    SDL_FreeSurface(p);
}

// Exo 2 sits low: the menu's correction
static int kt_raise(TTF_Font *font)
{
    const char *family = TTF_FontFaceFamilyName(font);
    return family && strncmp(family, "Exo 2", 5) == 0 ? (int)(0.075 * TTF_FontHeight(font)) : 0;
}

static bool kt_battery(int percent, bool charging, int *left)
{
    const BatteryPercentage_s *style = &theme()->batteryPercentage;
    SDL_Surface *icon = resource_getSurface(
        charging || percent > 100 ? BATTERY_CHARGING
        : percent < 5             ? BATTERY_0
        : percent < 15            ? BATTERY_20
        : percent < 45            ? BATTERY_50
        : percent < 70            ? BATTERY_80
                                  : BATTERY_100);
    TTF_Font *font = resource_getFont(BATTERY);
    if (icon == NULL || font == NULL)
        return false;
    SDL_Surface *text = NULL;
    if (style->visible && percent >= 0 && percent <= 100 && icon->w <= CUI_W) {
        char s[8];
        snprintf(s, sizeof(s), "%d%%", percent);
        const uint32_t c = kp_onDark(style->color.r, style->color.g, style->color.b);
        text = TTF_RenderUTF8_Blended(font, s, (SDL_Color){c >> 16, c >> 8, c});
    }
    const KpBatteryPlace p = kp_batteryPlace(icon->w, icon->h, text ? text->w : 0, text ? text->h : 0,
                                             style->fixed, style->textAlign == RIGHT ? 2 : style->textAlign == CENTER ? 1 : 0,
                                             style->offsetX, style->offsetY - kt_raise(font));
    kt_draw(icon, p.icon_x, p.icon_y);
    kt_draw(text, p.text_x, p.text_y);
    *left = text && p.text_x < p.icon_x ? p.text_x : p.icon_x;
    SDL_FreeSurface(text);
    return true;
}

// The font of the time over a video: the hints', or the battery's when a
// theme hides its hints with a size of 0 or 1
static TTF_Font *kt_timeFont(int max_size)
{
    static struct {
        int max;
        TTF_Font *font;
    } fonts[2];
    for (int i = 0; i < 2; i++) {
        if (fonts[i].max == max_size)
            return fonts[i].font;
        if (fonts[i].max)
            continue;
        const Theme_s *t = theme();
        int size = t->hint.size;
        if (size < 12 || size > 48)
            size = t->batteryPercentage.size;
        if (size < 12)
            size = 12;
        fonts[i].max = max_size;
        fonts[i].font = theme_loadFont(t->path, t->hint.font, size > max_size ? max_size : size);
        return fonts[i].font;
    }
    return NULL;
}

// Its width; 0 when the theme's font cannot be used
static int kt_time(const char *s, int right, int max_size, uint32_t color, bool draw)
{
    TTF_Font *font = kt_timeFont(max_size);
    int w = 0, h = 0;
    if (font == NULL || TTF_SizeUTF8(font, s, &w, &h) != 0 || w <= 0)
        return 0;
    if (draw) {
        SDL_Surface *text = TTF_RenderUTF8_Blended(font, s, (SDL_Color){color >> 16, color >> 8, color});
        if (text == NULL)
            return 0;
        kt_draw(text, right - w, 30 - h / 2 + theme()->batteryPercentage.offsetY - kt_raise(font));
        SDL_FreeSurface(text);
    }
    return w;
}

static void kt_use(void)
{
    kp_battery_like_menu = kt_battery;
    kp_time_like_video = kt_time;
}

#endif // KIDS_THEME_H__
