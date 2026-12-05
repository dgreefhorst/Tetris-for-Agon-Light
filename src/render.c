#include <stdio.h>
#include <string.h>
#include <agon/vdp.h>
#include <agon/mos.h>
#include <agon/timer.h>
#include "tetris.h"
#include "render.h"
#include "title.h"


/*
 * Palette indexes refer to the VDP's fixed 64 colour mode 8 palette:
 * 0-15 are the standard Agon colours, 16-63 the extended set.
 */

#define COL_BLACK    0
#define COL_WHITE    15
#define COL_NAVY     16
#define COL_SLATE    30
#define COL_STEEL    19
#define COL_DIM      34
#define COL_PANEL    16
#define COL_PANEL_ED 19
#define COL_CYAN     14
#define COL_YELLOW   62

/* Cathedral on the left, playfield in the middle, panel on the right.
   Playfield and panel are the same size: 100x200 pixels. */
#define WELL_PX_X   104
#define WELL_PX_Y    26
#define PANEL_PX_X  210
#define PANEL_PX_Y   26
#define PANEL_PX_W  100
#define PANEL_PX_H  200

static uint8_t shown[BOARD_H][BOARD_W];
static uint8_t want[BOARD_H][BOARD_W];
static bool ghost_at[BOARD_H][BOARD_W];
static bool last_ghost[BOARD_H][BOARD_W];
static int glyph_w = 8;
static int glyph_h = 8;
static bool overlay_shown;
static bool prompt_on;

/* ---------------------------------------------------------------- colours */

static uint8_t piece_colour(uint8_t type) {
    switch (type) {
        case PIECE_I: return COL_CYAN;
        case PIECE_O: return COL_YELLOW;
        case PIECE_T: return 41; /* violet     */
        case PIECE_S: return 36; /* green      */
        case PIECE_Z: return 53; /* rose       */
        case PIECE_J: return 22; /* cornflower */
        default:      return 54; /* orange     */
    }
}

static uint8_t shadow_colour(uint8_t type) {
    switch (type) {
        case PIECE_I: return 39;
        case PIECE_O: return 46;
        case PIECE_T: return 27;
        case PIECE_S: return 17;
        case PIECE_Z: return 40;
        case PIECE_J: return 28;
        default:      return 42;
    }
}

/* Board cells store piece type + 1, so the palette lives in one place. */
static uint8_t cell_colour(uint8_t cell) {
    return cell ? piece_colour((uint8_t)(cell - 1)) : 0;
}

static uint8_t cell_shadow(uint8_t cell) {
    return cell ? shadow_colour((uint8_t)(cell - 1)) : 0;
}

/* ------------------------------------------------------------- primitives */

static void fill(int x1, int y1, int x2, int y2, uint8_t colour) {
    vdp_set_graphics_fg_colour(GCOLMODE_COLOUR, colour);
    vdp_filled_rectangle(x1, y1, x2, y2);
}

static void box(int x1, int y1, int x2, int y2, uint8_t colour) {
    vdp_set_graphics_fg_colour(GCOLMODE_COLOUR, colour);
    vdp_rectangle(x1, y1, x2, y2);
}

void render_text(int x, int y, const char *s, uint8_t colour) {
    vdp_set_graphics_fg_colour(GCOLMODE_COLOUR, colour);
    vdp_move_to(x, y);
    printf("%s", s);
}

static void text_center(int cx, int y, const char *s, uint8_t colour) {
    render_text(cx - (int)strlen(s) * glyph_w / 2, y, s, colour);
}

/*
 * Clear the number's cell before drawing: the panel is redrawn in place, so a
 * shorter value (100 -> 93) would otherwise leave the old digits showing.
 */
static void value(int x, int y, const char *label, uint24_t v, uint8_t colour) {
    char buf[16];

    render_text(x, y, label, COL_DIM);

    fill(x - 1, y + glyph_h + 1, PANEL_PX_X + PANEL_PX_W - 6, y + glyph_h * 2 + 2,
         COL_PANEL);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)v);
    render_text(x, y + glyph_h + 2, buf, colour);
}

/* -------------------------------------------------------- playfield blocks */

static void block(int x, int y, uint8_t cell) {
    fill(x, y, x + CELL - 1, y + CELL - 1, cell_shadow(cell));
    fill(x + 1, y + 1, x + CELL - 2, y + CELL - 2, cell_colour(cell));
    fill(x + 2, y + 2, x + CELL - 4, y + 2, COL_WHITE);
}

/* Empty cell with the playfield's faint vertical grid line on its left edge. */
static void empty_cell(int8_t row, int8_t col) {
    int x = WELL_PX_X + col * CELL;
    int y = WELL_PX_Y + row * CELL;

    fill(x, y, x + CELL - 1, y + CELL - 1, COL_BLACK);
    if (col > 0) fill(x, y, x, y + CELL - 1, 17);
}

/* The original playfield: a dark well with thin vertical column lines. */
static void well_grid(void) {
    fill(WELL_PX_X, WELL_PX_Y, WELL_PX_X + BOARD_W * CELL - 1,
         WELL_PX_Y + BOARD_H * CELL - 1, COL_BLACK);

    /* The original playfield shows a faint vertical grid. */
    for (int c = 1; c < BOARD_W; c++) {
        int x = WELL_PX_X + c * CELL;
        fill(x, WELL_PX_Y, x, WELL_PX_Y + BOARD_H * CELL - 1, 17);
    }
}

/* Compose board + ghost + active piece and repaint only changed cells. */
void render_frame(void) {
    const piece_t *p = game_current_piece();
    uint8_t cell = (uint8_t)((p->type & 7) + 1);
    int ghost = game_ghost_y();

    for (int r = 0; r < BOARD_H; r++) {
        for (int c = 0; c < BOARD_W; c++) {
            want[r][c] = board[r][c];
            ghost_at[r][c] = false;
        }
    }

    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (!game_piece_bit(p->type, p->rot, r, c)) continue;
            int gx = p->x + c;
            int gy = ghost + r;
            if (gx < 0 || gx >= BOARD_W || gy < 0 || gy >= BOARD_H) continue;
            if (!want[gy][gx]) {
                want[gy][gx] = cell;
                ghost_at[gy][gx] = true;
            }
        }
    }

    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (!game_piece_bit(p->type, p->rot, r, c)) continue;
            int x = p->x + c;
            int y = p->y + r;
            if (x < 0 || x >= BOARD_W || y < 0 || y >= BOARD_H) continue;
            want[y][x] = cell;
            ghost_at[y][x] = false;
        }
    }

    for (int8_t r = 0; r < BOARD_H; r++) {
        for (int8_t c = 0; c < BOARD_W; c++) {
            if (shown[r][c] == want[r][c] && !ghost_at[r][c] && !last_ghost[r][c]) continue;
            shown[r][c] = want[r][c];
            last_ghost[r][c] = ghost_at[r][c];

            int x = WELL_PX_X + c * CELL;
            int y = WELL_PX_Y + r * CELL;
            empty_cell(r, c);
            if (ghost_at[r][c]) {
                box(x + 1, y + 1, x + CELL - 2, y + CELL - 2, cell_shadow(want[r][c]));
            } else if (want[r][c]) {
                block(x, y, want[r][c]);
            }
        }
    }
}

void render_flash_rows(int rows) {
    for (int i = 0; i < rows; i++) {
        int r = game_full_rows[i];
        for (int c = 0; c < BOARD_W; c++) {
            fill(WELL_PX_X + c * CELL, WELL_PX_Y + r * CELL,
                 WELL_PX_X + c * CELL + CELL - 1, WELL_PX_Y + r * CELL + CELL - 1, COL_WHITE);
            shown[r][c] = 0xFF;
            last_ghost[r][c] = false;
        }
    }
}

void render_invalidate_all(void) {
    for (int r = 0; r < BOARD_H; r++) {
        for (int c = 0; c < BOARD_W; c++) {
            shown[r][c] = 0xFF;
            last_ghost[r][c] = false;
        }
    }
}

/* -------------------------------------------------------------- side panel */

static void next_preview(uint8_t type) {
    int box_size = 64;
    int ox = PANEL_PX_X + (PANEL_PX_W - box_size) / 2;
    int oy = PANEL_PX_Y + 20;
    int size = 13;

    fill(ox, oy, ox + box_size, oy + box_size, COL_BLACK);
    box(ox, oy, ox + box_size, oy + box_size, COL_PANEL_ED);

    int px = ox + (box_size - size * 4) / 2;
    int py = oy + (box_size - size * 4) / 2;

    uint8_t colour = piece_colour(type), shadow = shadow_colour(type);
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (!game_piece_bit(type, 0, r, c)) continue;
            int x = px + c * size;
            int y = py + r * size;
            fill(x, y, x + size - 1, y + size - 1, shadow);
            fill(x + 1, y + 1, x + size - 2, y + size - 2, colour);
            fill(x + 2, y + 2, x + size - 5, y + 2, COL_WHITE);
        }
    }
}

void render_panel(uint24_t score, uint16_t level, uint16_t lines, uint8_t next) {
    next_preview(next);

    int x = PANEL_PX_X + 10;
    value(x, PANEL_PX_Y + 96, "SCORE", score, COL_WHITE);
    value(x, PANEL_PX_Y + 124, "LEVEL", level, COL_YELLOW);
    value(x, PANEL_PX_Y + 152, "LINES", lines, COL_CYAN);
}

/* Everything that is not the playfield: background, frames, labels. */
void render_panel_chrome(void) {
    fill(PANEL_PX_X, PANEL_PX_Y, PANEL_PX_X + PANEL_PX_W, PANEL_PX_Y + PANEL_PX_H,
         COL_PANEL);
    box(PANEL_PX_X, PANEL_PX_Y, PANEL_PX_X + PANEL_PX_W, PANEL_PX_Y + PANEL_PX_H,
        COL_PANEL_ED);
    for (int y = PANEL_PX_Y + 92; y < PANEL_PX_Y + PANEL_PX_H - 8; y += 28) {
        fill(PANEL_PX_X + 2, y, PANEL_PX_X + PANEL_PX_W - 2, y, COL_PANEL_ED);
    }

    render_text(PANEL_PX_X + 10, PANEL_PX_Y + 6, "NEXT", COL_CYAN);
}

void render_chrome(void) {
    fill(0, 0, 319, 239, COL_BLACK);

    /* Cathedral on the left, matching the title screen's artwork. */
    cathedral_draw(52, PANEL_PX_Y + 168);

    /* Playfield in the middle. */
    fill(WELL_PX_X - 4, WELL_PX_Y - 4, WELL_PX_X + BOARD_W * CELL + 2,
         WELL_PX_Y + BOARD_H * CELL + 2, COL_STEEL);
    well_grid();

    render_panel_chrome();
}

/* Switch to the game's screen mode and forget everything we drew before. */
void render_begin_game(void) {
    vdp_mode(8);
    vdp_cursor_enable(false);
    vdp_set_pixel_coordinates();
    vdp_write_at_graphics_cursor();
    vdp_graphics_origin(0, 0);

    if (sys_vars->scrCols && sys_vars->scrWidth) glyph_w = sys_vars->scrWidth / sys_vars->scrCols;
    if (sys_vars->scrRows && sys_vars->scrHeight) glyph_h = sys_vars->scrHeight / sys_vars->scrRows;
    if (glyph_w < 4) glyph_w = 8;
    if (glyph_h < 4) glyph_h = 8;

    render_invalidate_all();
    overlay_shown = false;
}

/* Wait for the display's vertical blank so a redraw never tears. */
void render_present(void) {
    vdp_swap();
}

/* ----------------------------------------------------------------- overlay */

void render_overlay(const char *title, const char *sub, uint8_t accent) {
    int cx = WELL_PX_X + BOARD_W * CELL / 2;
    int top = 96;
    int bottom = top + glyph_h * 2 + 22;

    int w = (int)strlen(title) > (int)strlen(sub) ? (int)strlen(title) : (int)strlen(sub);
    int half = (w * glyph_w) / 2 + 4;
    int left = cx - half;
    int right = cx + half;
    if (left < 2) left = 2;
    if (right > PANEL_PX_X - 2) right = PANEL_PX_X - 2;

    fill(left - 2, top - 2, right + 2, bottom + 2, COL_BLACK);
    fill(left, top, right, bottom, COL_PANEL);
    fill(left, top, right, top + 1, accent);
    fill(left, bottom - 1, right, bottom, accent);

    text_center(cx, top + 6, title, accent);
    text_center(cx, top + glyph_h + 10, sub, COL_DIM);
    overlay_shown = true;
}

void render_clear_overlay(void) {
    if (!overlay_shown) return;
    overlay_shown = false;
    render_chrome();
    render_invalidate_all();
    render_frame();
}

/* --------------------------------------------------------------------- init */

void render_init(void) {
    /* Mode 8 is the single-buffered 320x240 / 64 colour mode. The playfield
       uses it because the frame-diff cache assumes the visible buffer keeps
       what we last drew; with double buffering the hidden buffer is two frames
       old, which leaves stale cells behind. The title screen switches to
       double buffering only while it builds, then switches back. */
    vdp_mode(8);
    vdp_cursor_enable(false);
    vdp_set_pixel_coordinates();
    vdp_write_at_graphics_cursor();
    vdp_graphics_origin(0, 0);

    if (sys_vars->scrCols && sys_vars->scrWidth) glyph_w = sys_vars->scrWidth / sys_vars->scrCols;
    if (sys_vars->scrRows && sys_vars->scrHeight) glyph_h = sys_vars->scrHeight / sys_vars->scrRows;
    if (glyph_w < 4) glyph_w = 8;
    if (glyph_h < 4) glyph_h = 8;

    overlay_shown = false;
    prompt_on = true;
}
