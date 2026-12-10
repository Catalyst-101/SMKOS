#ifndef PHASE8_LAYOUT_H
#define PHASE8_LAYOUT_H

/* Calculator coordinates are relative to the window, including its title bar.
   Keep drawing and pointer handling on the same geometry. */
static inline unsigned p8_calc_key_width(unsigned window_width)
{
    unsigned available = window_width > 40U ? window_width - 40U : 0U;
    unsigned width = available / 4U;
    return width < 100U ? width : 100U;
}

static inline unsigned p8_calc_key_step(unsigned window_width)
{
    return p8_calc_key_width(window_width) + 4U;
}

static inline int p8_calc_key_at(unsigned window_width, unsigned x, unsigned y,
                                 unsigned *row, unsigned *col)
{
    if (x < 14U || y < 129U || y >= 303U) return 0;
    unsigned step = p8_calc_key_step(window_width);
    unsigned width = p8_calc_key_width(window_width);
    unsigned local_x = x - 14U;
    unsigned local_y = y - 129U;
    *row = local_y / 29U;
    *col = local_x / step;
    return *row < 6U && *col < 4U &&
           local_x % step < width && local_y % 29U < 25U;
}

#endif
