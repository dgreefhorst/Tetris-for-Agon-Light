#include <stdio.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/mos.h>
#include "title.h"

/*
 * Title screen after the original Mirrorsoft release: black night sky, Saint
 * Basil's in saturated red/blue/gold, fireworks, and a big red TETRIS wordmark
 * with the mirrored R. No frame: the art runs to the edges.
 *
 * Everything is drawn with rectangles so it stays crisp at 320x240.
 */

#define INK        0
#define WHITE      15
#define RED        9
#define RED_HI     52
#define RED_LO     25
#define RED_DEEP   40
#define GOLD       62
#define GOLD_MID   58
#define GOLD_LO    46
#define BLUE       4
#define BLUE_HI    22
#define BLUE_PALE  47
#define GREEN      36
#define GREEN_HI   10
#define DARK       16
#define HINT       47

static int gw = 8;

static void fill(int x1, int y1, int x2, int y2, uint8_t c) {
    if (x2 < x1 || y2 < y1) return;
    vdp_set_graphics_fg_colour(GCOLMODE_COLOUR, c);
    vdp_filled_rectangle(x1, y1, x2, y2);
}

static void text_center(int cx, int y, const char *s, uint8_t c) {
    vdp_set_graphics_fg_colour(GCOLMODE_COLOUR, c);
    vdp_move_to(cx - (int)strlen(s) * gw / 2, y);
    printf("%s", s);
}

/* ------------------------------------------------------------------ domes */

/* Index 0 is the skirt, index 23 the tip: flared foot, full bulb, needle point. */
static const uint8_t onion_profile[24] = {
    74, 90, 99, 102, 101, 97, 91, 84, 76, 68, 60, 52,
    45, 38, 32, 26, 21, 16, 12, 9, 6, 4, 2, 0
};

static void dome(int cx, int base, int w, uint8_t body, uint8_t trim, uint8_t shade,
                 bool striped) {
    int h = (w * 3) / 2;
    int half_w = w / 2;

    /* Drum under the dome. */
    fill(cx - half_w + 1, base - 3, cx + half_w - 1, base, shade);
    fill(cx - half_w + 1, base - 3, cx + half_w - 1, base - 3, trim);

    for (int i = 0; i < h; i++) {
        int t = (i * 24) / h;
        if (t > 23) t = 23;
        int half = (half_w * onion_profile[t]) / 100;
        int y = base - 4 - i;

        uint8_t c = (striped && ((i / 3) & 1)) ? trim : body;
        fill(cx - half, y, cx + half, y, c);
        if (half > 3) fill(cx + half - half / 3, y, cx + half, y, shade);
    }

    /* Spire and cross. */
    int top = base - 4 - h;
    fill(cx, top - 7, cx, top - 1, GOLD_MID);
    fill(cx - 2, top - 5, cx + 2, top - 5, GOLD);
}

/* ------------------------------------------------------------- cathedral */

/* Arched gallery tying the drums together along the front. */
static void gallery(int x1, int x2, int base) {
    fill(x1, base - 16, x2, base, RED);
    fill(x1, base - 16, x2, base - 15, WHITE);

    for (int x = x1 + 3; x < x2 - 2; x += 9) {
        fill(x, base - 12, x + 4, base - 1, RED_DEEP);
        fill(x, base - 13, x + 4, base - 13, WHITE);
        fill(x, base - 12, x, base - 1, WHITE);
        fill(x + 4, base - 12, x + 4, base - 1, WHITE);
    }
    fill(x1, base, x2, base + 3, RED_LO);
    fill(x1, base, x2, base, RED_HI);
}

/* Tall drum with arched windows, a dentil cornice and an onion dome on top. */
static void drum(int cx, int base, int w, int h, uint8_t body, uint8_t trim, uint8_t shade) {
    int half = w / 2;

    fill(cx - half, base - h, cx + half, base, RED);
    fill(cx + half - 3, base - h, cx + half, base, RED_LO);
    fill(cx - half, base - h, cx - half, base, RED_HI);

    /* Tall arched windows, the cathedral's signature facade detail. */
    for (int i = -1; i <= 1; i++) {
        int wx = cx + i * (half / 2 + 1);
        int wh = (h * 2) / 5;
        fill(wx - 1, base - wh - 3, wx + 1, base - 4, DARK);
        fill(wx - 1, base - wh - 4, wx + 1, base - wh - 4, WHITE);
        fill(wx - 1, base - wh - 3, wx - 1, base - 4, WHITE);
        fill(wx + 1, base - wh - 3, wx + 1, base - 4, WHITE);
    }

    /* White cornice with dentils. */
    fill(cx - half, base - h - 4, cx + half, base - h - 4, WHITE);
    fill(cx - half, base - h - 3, cx + half, base - h - 1, RED_DEEP);
    for (int x = cx - half; x < cx + half; x += 3)
        fill(x, base - h - 3, x, base - h - 2, WHITE);

    dome(cx, base - h - 5, w + 4, body, trim, shade, true);
}

void cathedral_draw(int cx, int base) {
    gallery(cx - 78, cx + 78, base);

    /* Four tall drums, staggered in height like the real building. */
    drum(cx - 56, base - 14, 20, 26, GREEN, GREEN_HI, DARK);
    drum(cx + 52, base - 14, 20, 30, BLUE_PALE, WHITE, DARK);
    drum(cx - 26, base - 16, 22, 38, BLUE_HI, BLUE_PALE, DARK);
    drum(cx + 26, base - 16, 22, 34, RED_HI, WHITE, RED_LO);

    /*
      Central tent. Tall and narrow with almost straight sides and a slight
      flare at the foot; a wide taper reads as a triangle, which is wrong.
     */
    {
        int top = base - 96;
        int bottom = base - 24;
        int half = 11;

        for (int y = top; y < bottom; y++) {
            /* Straight sides all the way up, only the last few rows taper. */
            int w = half;
            int from_top = y - top;
            if (from_top < 8) w = half - (8 - from_top);

            fill(cx - w, y, cx + w, y, RED);
            if (w > 3) fill(cx + w - w / 3, y, cx + w, y, RED_LO);

            /* Cream corbel band every few rows. */
            if (from_top % 8 == 4) fill(cx - w, y, cx + w, y, WHITE);
        }

        /* Gilded onion on the very top. */
        dome(cx, top + 5, 17, GOLD, GOLD_MID, GOLD_LO, false);
    }

    /* Two small gold chapels between the tall drums. */
    drum(cx - 40, base - 12, 13, 16, GOLD, GOLD_MID, GOLD_LO);
    drum(cx + 40, base - 12, 13, 18, GOLD, GOLD_MID, GOLD_LO);
}

/* -------------------------------------------------------------- fireworks */

static void firework(int cx, int cy, int r, uint8_t c1, uint8_t c2) {
    static const int8_t dx[16] = { 0, 38, 71, 92, 100, 92, 71, 38,
                                   0, -38, -71, -92, -100, -92, -71, -38 };
    static const int8_t dy[16] = { -100, -92, -71, -38, 0, 38, 71, 92,
                                   100, 92, 71, 38, 0, -38, -71, -92 };

    for (int i = 0; i < 16; i++) {
        int x = cx + dx[i] * r / 100;
        int y = cy + dy[i] * r / 100;
        fill(x, y, x, y, (i & 1) ? c1 : c2);
        int x2 = cx + dx[i] * r / 170;
        int y2 = cy + dy[i] * r / 170;
        fill(x2, y2, x2, y2, (i & 1) ? c2 : c1);
    }
}

/* ------------------------------------------------------------ TETRIS logo */

/*
 * 5x9 letterforms with 2-cell stems but open counters: at this scale a filled
 * bowl turns into a blob, so the R keeps a visible hole and a diagonal leg.
 */
/*
 * 7x9 letterforms. Wider than tall-stem 5x9, so the R can hold an open counter
 * and a real diagonal leg at this size. Bit 6 is the leftmost column.
 */
#define GW 7

static const uint8_t glyphs[5][9] = {
    /* T */ { 0x7F, 0x7F, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08 },
    /* E */ { 0x7F, 0x7F, 0x40, 0x40, 0x7C, 0x40, 0x40, 0x7F, 0x7F },
    /* R */ { 0x7C, 0x7E, 0x43, 0x43, 0x7E, 0x7C, 0x46, 0x43, 0x41 },
    /* I */ { 0x7F, 0x7F, 0x08, 0x08, 0x08, 0x08, 0x08, 0x7F, 0x7F },
    /* S */ { 0x3F, 0x7F, 0x40, 0x60, 0x3E, 0x03, 0x03, 0x7F, 0x7E },
};

/*
 * The wordmark is drawn as solid letterforms, not as individual bevelled cells:
 * per-cell bevels at this size shred the letters into stripes. Shape comes from
 * a dark drop shadow plus a gold lip along the top edge of each column.
 */
static bool cell_on(uint8_t idx, int row, int col) {
    if (row < 0 || row > 8 || col < 0 || col >= GW) return false;
    return (glyphs[idx][row] >> (GW - 1 - col)) & 1;
}

static void logo_char(int x, int y, int s, uint8_t idx, bool mirror) {
    /* Shadow first, offset by one pixel. */
    for (int row = 0; row < 9; row++)
        for (int col = 0; col < GW; col++) {
            int c = mirror ? (GW - 1 - col) : col;
            if (!cell_on(idx, row, c)) continue;
            fill(x + col * s + 2, y + row * s + 2,
                 x + col * s + s + 1, y + row * s + s + 1, RED_DEEP);
        }

    /* Solid body. */
    for (int row = 0; row < 9; row++)
        for (int col = 0; col < GW; col++) {
            int c = mirror ? (GW - 1 - col) : col;
            if (!cell_on(idx, row, c)) continue;
            fill(x + col * s, y + row * s,
                 x + col * s + s - 1, y + row * s + s - 1, RED);
        }

    /* Gold lip on the top edge of every column, and a lit left edge. */
    for (int col = 0; col < GW; col++) {
        int c = mirror ? (GW - 1 - col) : col;
        for (int row = 0; row < 9; row++) {
            if (!cell_on(idx, row, c)) continue;
            int px = x + col * s;
            int py = y + row * s;
            if (!cell_on(idx, row - 1, c)) fill(px, py, px + s - 1, py, GOLD_MID);
            if (!cell_on(idx, row, c - 1)) fill(px, py + 1, px, py + s - 1, RED_HI);
            break;
        }
    }
}

static void logo(void) {
    const int s = 4;
    const int gap = 5;
    const int top = 186;
    static const uint8_t word[6] = { 0, 1, 0, 2, 3, 4 };
    const int lw = GW * s;
    int x = 160 - (6 * lw + 5 * gap) / 2;

    for (int i = 0; i < 6; i++)
        logo_char(x + i * (lw + gap), top, s, word[i], i == 3);
}

/* ----------------------------------------------------------------- public */

void title_draw(void) {
    /* Build off-screen so the scene appears complete in one go. */
    vdp_mode(136);
    vdp_cursor_enable(false);
    vdp_set_pixel_coordinates();
    vdp_write_at_graphics_cursor();
    vdp_graphics_origin(0, 0);

    fill(0, 0, 319, 239, INK);

    firework(70, 46, 20, GREEN_HI, GREEN);
    firework(248, 34, 24, GOLD, GOLD_LO);
    firework(296, 74, 15, GREEN_HI, GREEN);

    cathedral_draw(160, 170);
    logo();

    text_center(160, 10, "ARROWS MOVE   UP/X ROTATE", HINT);
    text_center(160, 232, "PUSH SPACE BAR", WHITE);

    vdp_swap();
    vdp_swap();
}

void title_tick(void) {
    /* Static screen. */
}
