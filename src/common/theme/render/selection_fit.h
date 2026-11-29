#ifndef RENDER_SELECTION_FIT_H__
#define RENDER_SELECTION_FIT_H__

/* How the theme's selected-row picture (bg-list-s.png) is fitted to a row
 * of the new look. SDL-free so it can be unit tested.
 *
 * first, count: the picture's rows that show (alpha over 0). The shown part
 * keeps its height when it fits the row (Silky RedOnion: a 50 px bar in a
 * 60 px picture stays 50 px in the 56 and 50 px rows) and is made smaller
 * only when it is taller than the row (a full 56 px picture in a 50 px
 * row). *zy: the vertical scale. Returns the row of the scaled picture to
 * draw at the row's top: the shown part ends up in the middle of the row
 * (negative when it is shorter than the row and starts lower in it). */
static inline int selectionFit(int first, int count, int row_h, double *zy)
{
    *zy = count > row_h && count > 0 ? (double)row_h / count : 1.0;
    int top = (int)(first * *zy), shown = (int)(count * *zy);
    if (shown > row_h)
        shown = row_h;
    return top - (row_h - shown) / 2;
}

#endif // RENDER_SELECTION_FIT_H__
