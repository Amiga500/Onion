// The page made in ordinary memory on its way to the screen: turned, all of
// it or a part, nothing written elsewhere.

#include "onion_test.h"

#include <stdbool.h>

#define PAGE_TURNED 1
#include "utils/page_show.h"

static SDL_Surface *surface(int w, int h)
{
    return SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 32, 0xff0000, 0xff00, 0xff, 0);
}

static uint32_t *at(SDL_Surface *s, int x, int y)
{
    return (uint32_t *)((uint8_t *)s->pixels + y * s->pitch) + x;
}

TEST(the_whole_page_is_turned)
{
    SDL_Surface *to = surface(37, 11), *page = page_make(to);
    ASSERT_TRUE(page != NULL && page->w == 37 && page->h == 11 && page->format->Rmask == to->format->Rmask);
    for (int y = 0; y < 11; y++)
        for (int x = 0; x < 37; x++)
            *at(page, x, y) = y * 100 + x;
    page_put(page, to, NULL);
    int bad = 0;
    for (int y = 0; y < 11; y++)
        for (int x = 0; x < 37; x++)
            bad += *at(to, 36 - x, 10 - y) != (uint32_t)(y * 100 + x);
    ASSERT_EQ(bad, 0);
    SDL_FreeSurface(to);
    SDL_FreeSurface(page);
}

TEST(a_part_goes_to_its_place_and_nowhere_else)
{
    const SDL_Rect parts[] = {{3, 2, 20, 4}, {-5, -3, 12, 6}, {30, 8, 60, 60}, {0, 0, 37, 1}, {40, 2, 5, 5}, {5, 20, 5, 5}};
    SDL_Surface *to = surface(37, 11), *page = page_make(to);
    SDL_FillRect(page, NULL, 7);
    for (int i = 0; i < 6; i++) {
        const SDL_Rect p = parts[i];
        int bad = 0;
        SDL_FillRect(to, NULL, 1);
        page_put(page, to, &p);
        for (int y = 0; y < 11; y++)
            for (int x = 0; x < 37; x++) {
                const bool in = x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h;
                bad += *at(to, 36 - x, 10 - y) != (in ? 7u : 1u);
            }
        ASSERT_EQ(bad, 0);
    }
    SDL_FreeSurface(to);
    SDL_FreeSurface(page);
}

// The order of the pictures' files: red in the lowest byte
static SDL_Surface *picture(int w, int h, uint32_t alpha)
{
    SDL_Surface *s = SDL_CreateRGBSurface(SDL_SWSURFACE | SDL_SRCALPHA, w, h, 32, 0xff, 0xff00, 0xff0000, 0xff000000);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            *at(s, x, y) = alpha << 24 | (uint32_t)(y * 7 & 255) << 16 | (uint32_t)(x * 5 & 255) << 8 | (uint32_t)((x + y) & 255);
    return s;
}

TEST(a_solid_picture_in_the_order_of_the_page)
{
    SDL_Surface *to = surface(8, 8), *s = page_picture(picture(37, 11, 255), to);
    ASSERT_TRUE(s->w == 37 && s->h == 11);
    ASSERT_EQ(s->format->Rmask, to->format->Rmask);
    ASSERT_EQ(s->format->Amask, 0);
    ASSERT_EQ(s->flags & SDL_SRCALPHA, 0); // copied, not blended
    int bad = 0;
    for (int y = 0; y < 11; y++)
        for (int x = 0; x < 37; x++)
            bad += *at(s, x, y) != ((uint32_t)((x + y) & 255) << 16 | (uint32_t)(x * 5 & 255) << 8 | (uint32_t)(y * 7 & 255));
    ASSERT_EQ(bad, 0);
    SDL_FreeSurface(to);
    SDL_FreeSurface(s);
}

TEST(a_see_through_picture_keeps_what_shows_through)
{
    SDL_Surface *to = surface(8, 8), *in = picture(37, 11, 255);
    *at(in, 36, 10) = 0x40123456; // one pixel is enough
    SDL_Surface *s = page_picture(in, to);
    ASSERT_EQ(s->format->Rmask, to->format->Rmask);
    ASSERT_EQ(s->format->Amask, 0xff000000);
    ASSERT_TRUE(s->flags & SDL_SRCALPHA);
    ASSERT_EQ(*at(s, 36, 10), 0x40563412);
    ASSERT_EQ(*at(s, 0, 0), 0xff000000);
    SDL_FreeSurface(s);
    SDL_FreeSurface(to);
}

TEST(what_cannot_be_done_is_given_back)
{
    SDL_Surface *to = surface(8, 8);
    ASSERT_TRUE(page_picture(NULL, to) == NULL);
    SDL_Surface *s = picture(5, 5, 255);
    ASSERT_TRUE(page_picture(s, NULL) == s);
    SDL_FreeSurface(s);
    s = SDL_CreateRGBSurface(SDL_SWSURFACE, 5, 5, 32, 0xff, 0xff00, 0xff0000, 0);
    SDL_SetAlpha(s, SDL_SRCALPHA, 100); // faint as a whole
    ASSERT_TRUE(page_picture(s, to) == s);
    SDL_FreeSurface(s);
    s = SDL_CreateRGBSurface(SDL_SWSURFACE, 5, 5, 24, 0xff, 0xff00, 0xff0000, 0);
    ASSERT_TRUE(page_picture(s, to) == s);
    SDL_FreeSurface(s);
    SDL_FreeSurface(to);
}

int main(void)
{
    RUN_TEST(the_whole_page_is_turned);
    RUN_TEST(a_part_goes_to_its_place_and_nowhere_else);
    RUN_TEST(a_solid_picture_in_the_order_of_the_page);
    RUN_TEST(a_see_through_picture_keeps_what_shows_through);
    RUN_TEST(what_cannot_be_done_is_given_back);
    TEST_REPORT();
    return test_failures;
}
