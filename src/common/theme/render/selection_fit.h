#ifndef RENDER_SELECTION_FIT_H__
#define RENDER_SELECTION_FIT_H__

/* How the theme's selected-row picture (bg-list-s.png) is fitted to a row
 * of the new look. SDL-free so it can be unit tested.
 *
 * first, count: the picture's rows that show (alpha over 0). The shown part
 * keeps its height when it fits the row (a 50 px bar in a 60 px picture
 * stays 50 px in the 56 and 50 px rows, as Silky RedOnion's was before
 * 4.6.0 beta 6) and is made smaller only when it is taller than the row
 * (Silky RedOnion's full 60 px bar: 56 px in a 56 px row, 50 in a 50 px
 * one; its 90 px large bar fits the 90 px large rows). *zy: the vertical scale. Returns the row of the scaled picture to
 * draw at the row's top: the shown part ends up in the middle of the row
 * (negative when it is shorter than the row and starts lower in it). */
/* The picture's rows that show, from each row's highest alpha: at least
 * half opaque. A faint shadow around a bar (Silky RedOnion's before 4.6.0
 * beta 6: alpha 1 to 17 on the 3 rows above and below its 50 px bar) does
 * not count: counted, it made the bar 56 px and shrank it to 44 in a 50 px
 * row.
 * When they are less than half of the picture they are not a bar but a line
 * or a marker, and where it sits in the row is part of the picture (the Look
 * editor's Underline: 3 rows at the bottom, under a glow; RetroRama: 5 rows).
 * All its rows count then, as MainUI draws it: centred by its few opaque
 * rows, the line went through the middle of the text. */
#define SELECTION_SHOWN_ALPHA 128

static inline void selectionRows(const unsigned char *row_alpha, int rows, int *first, int *count)
{
    int top = -1, bottom = -1;
    for (int y = 0; y < rows; y++)
        if (row_alpha[y] >= SELECTION_SHOWN_ALPHA) {
            if (top < 0)
                top = y;
            bottom = y;
        }
    *first = top < 0 ? 0 : top;
    *count = top < 0 ? 0 : bottom - top + 1;
    if (*count > 0 && *count * 2 < rows) {
        *first = 0;
        *count = rows;
    }
}

static inline int selectionFit(int first, int count, int row_h, double *zy)
{
    *zy = count > row_h && count > 0 ? (double)row_h / count : 1.0;
    int top = (int)(first * *zy), shown = (int)(count * *zy);
    if (shown > row_h)
        shown = row_h;
    return top - (row_h - shown) / 2;
}

#endif // RENDER_SELECTION_FIT_H__
