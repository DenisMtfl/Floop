/* SPDX-License-Identifier: GPL-3.0-only
 * The start's logo (vis.h), drawn into each tile. (The visualiser's pictures were here until 3.17.14.)
 * Written for this project. */
#include "vis.h"
#include "gfx.h"
#include "ui.h"

static uint32_t SPL_MS;
static const char *SPL_VER;
static int clip(float x0, float y0, float x1, float y1, int *bx, int *by, int *ex, int *ey)
{
    int tx, ty, tw, th; gfx_tile(&tx, &ty, &tw, &th);       /* (only the tile's part: the work a tile asks, not the shape's) */
    if (!(x0 > -1e4f && x1 < 1e4f && y0 > -1e4f && y1 < 1e4f)) return 0;
    *bx = (int)x0 - 1; *by = (int)y0 - 1; *ex = (int)x1 + 2; *ey = (int)y1 + 2;
    if (*bx < tx) *bx = tx;
    if (*by < ty) *by = ty;
    if (*ex > tx + tw) *ex = tx + tw;
    if (*ey > ty + th) *ey = ty + th;
    return *bx < *ex && *by < *ey;
}
static void cov_px(int x, int y, float c, uint16_t col) { if (c > 0.0f) gfx_fill_a(x, y, col, c >= 1.0f ? 32u : (unsigned)(c * 32.0f)); }
static void capsule(float ax, float ay, float bx, float by, float w, uint16_t col)
{
    float R = w * 0.5f; int x0, y0, x1, y1;
    if (!clip((ax < bx ? ax : bx) - R, (ay < by ? ay : by) - R, (ax > bx ? ax : bx) + R, (ay > by ? ay : by) + R, &x0, &y0, &x1, &y1)) return;
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, il = l2 > 0.0f ? 1.0f / l2 : 0.0f;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float px = (float)x + 0.5f - ax, py = (float)y + 0.5f - ay, t = (px * dx + py * dy) * il;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
        if (d2 < (R + 1.0f) * (R + 1.0f)) cov_px(x, y, R + 0.5f - (d2 + R * R) / (2.0f * R), col);
    }
}
void vis_splash(uint32_t ms, const char *ver, const uint16_t *col)
{
    SPL_MS = ms;
    SPL_VER = ver;
    (void)col;
}
static unsigned intro_alpha(uint32_t start, uint32_t duration)
{
    if (SPL_MS <= start) return 0;
    if (SPL_MS - start >= duration) return 32;
    return (unsigned)((SPL_MS - start) * 32u / duration);
}
static void intro_path(const int16_t points[8][2], uint32_t ms, uint16_t color, float width)
{
    for (int k = 0; k < 7 && ms; k++) {
        float ax = (float)points[k][0], ay = (float)points[k][1];
        float progress = ms >= 100u ? 1.0f : (float)ms * 0.01f;
        float bx = ax + ((float)points[k + 1][0] - ax) * progress;
        float by = ay + ((float)points[k + 1][1] - ay) * progress;
        capsule(ax, ay, bx, by, width, color);
        if (ms <= 100u) break;
        ms -= 100u;
    }
}
void vis_splash_draw(void)
{
    static const int16_t left[8][2] = {
        {120, 88}, {92, 60}, {72, 60}, {53, 79},
        {53, 98}, {72, 117}, {92, 117}, {120, 88}
    };
    static const int16_t right[8][2] = {
        {120, 88}, {148, 60}, {168, 60}, {187, 79},
        {187, 98}, {168, 117}, {148, 117}, {120, 88}
    };
    const uint16_t bg = RGB(8, 12, 20), cyan = RGB(57, 237, 214), violet = RGB(155, 124, 255);
    const uint16_t white = RGB(236, 243, 250), dim = RGB(140, 164, 184);
    gfx_fill(0, 0, GFX_W, GFX_H, bg);

    /* Dark signal paths remain visible while the bright strokes are traced. */
    intro_path(left, 700u, gfx_mix(bg, cyan, 5), 9.0f);
    intro_path(right, 700u, gfx_mix(bg, violet, 5), 9.0f);
    uint32_t lt = SPL_MS > 100u ? SPL_MS - 100u : 0u;
    uint32_t rt = SPL_MS > 390u ? SPL_MS - 390u : 0u;
    intro_path(left, lt, cyan, 7.0f);
    intro_path(right, rt, violet, 7.0f);

    /* The crossing becomes a small illuminated junction once both paths meet. */
    unsigned a = intro_alpha(1070u, 240u);
    if (a) gfx_disc(120, 88, 3, gfx_mix(bg, white, a));

    gfx_condense(100);
    gfx_spacing(3);
    gfx_text_c(&font_l, 120, 148, "FLOOP", gfx_mix(bg, white, intro_alpha(850u, 360u)));
    gfx_spacing(2);
    gfx_text_c(&font_s, 120, 177, "FM-1", gfx_mix(bg, cyan, intro_alpha(1150u, 360u)));
    gfx_spacing(0);
    if (SPL_VER && SPL_MS > 1550u)
        gfx_text_c(&font_s, 120, 205, SPL_VER, gfx_mix(bg, dim, intro_alpha(1550u, 350u)));

    uint32_t ms = SPL_MS > VIS_SPLASH_MS ? VIS_SPLASH_MS : SPL_MS;
    int w = (int)(96u * ms / VIS_SPLASH_MS);
    gfx_fill(72, 230, 96, 2, gfx_mix(bg, dim, 7));
    if (w) gfx_fill(72, 230, w, 2, cyan);
}
