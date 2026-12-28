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

int main(void)
{
    RUN_TEST(the_whole_page_is_turned);
    RUN_TEST(a_part_goes_to_its_place_and_nowhere_else);
    TEST_REPORT();
    return test_failures;
}
