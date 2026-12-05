#include <stdio.h>
#include <stdlib.h>
#include <agon/vdp.h>
#include <agon/timer.h>
#include "tetris.h"
#include "render.h"
#include "audio.h"
#include "title.h"
#include "input.h"

typedef struct {
    uint24_t score;
    uint16_t level;
    uint16_t lines;
} stats_t;

static int8_t key_dx(uint8_t key) {
    if (key == KEY_LEFT || key == KEY_KP_4) return -1;
    if (key == KEY_RIGHT || key == KEY_KP_6) return 1;
    return 0;
}

static uint16_t score_for(uint16_t level, int rows) {
    static const uint16_t base[5] = { 0, 100, 300, 500, 800 };
    if (rows <= 0) return 0;
    if (rows > 4) rows = 4;
    return (uint16_t)(base[rows] * level);
}

/*
 * Gravity per level, in centiseconds (sys_vars->time counts centiseconds).
 * Level 1 starts at ~0.5 s per row and each level removes 4 cs, so the pace
 * roughly doubles by level 8 and is capped at 8 cs (~12 rows/s) from level 11.
 */
static uint32_t drop_ticks(uint16_t level) {
    int cs = 52 - (int)(level - 1) * 4;
    if (cs < 8) cs = 8;
    return (uint32_t)cs;
}

/*
 * Land the active piece, resolve completed rows and spawn the next piece.
 * Returns false when the new piece cannot be placed (game over).
 */
/* Redraw the playfield and put it on screen. Every visual change goes through
   here: in double-buffered mode a draw without a swap is invisible. */
static void refresh_board(void) {
    render_frame();
    render_present();
}

static bool land_piece(stats_t *st) {
    int rows = game_lock();
    audio_sfx_lock();

    if (rows) {
        audio_sfx_line(rows);
        render_flash_rows(rows);
        delay(90);
        game_collapse(rows);

        uint16_t new_level = (uint16_t)(1 + (st->lines + rows) / 10);

        st->lines = (uint16_t)(st->lines + rows);
        st->score += score_for(st->level, rows);

        if (new_level > st->level) {
            st->level = new_level;
        }

        render_invalidate_all();
    }

    if (!game_spawn_next()) return false;

    render_frame();
    render_panel(st->score, st->level, st->lines, game_next_type());
    render_present();
    return true;
}

static void new_game(stats_t *st, bool *paused, uint32_t *next_drop) {
    srand((unsigned int)sys_vars->time);

    game_reset();

    st->score = 0;
    st->level = 1;
    st->lines = 0;
    *paused = false;
    *next_drop = sys_vars->time;

    game_spawn_next();
}

static bool title_screen(void) {
    title_draw();
    render_present();

    for (;;) {
        uint8_t key = input_press();
        if (key == KEY_ESCAPE || key == KEY_Q) return false;
        if (key == KEY_SPACE || key == KEY_ENTER) return true;
    }
}

int main(void) {
    stats_t st;
    bool paused;
    uint32_t next_drop;
    bool quit = false;

    render_init();
    audio_init();
    input_init();

    if (!title_screen()) {
        input_deinit();
        vdp_clear_screen();
        vdp_cursor_enable(true);
        return 0;
    }

    render_begin_game();
    new_game(&st, &paused, &next_drop);
    render_chrome();
    render_invalidate_all();
    render_frame();
    render_panel(st.score, st.level, st.lines, game_next_type());

    while (!quit) {
        uint8_t key = input_press();
        uint8_t repeat = input_repeat();
        uint32_t now = sys_vars->time;
        bool over = false;


        if (key == KEY_ESCAPE || key == KEY_Q) break;

        if (key == KEY_P) {
            paused = !paused;
            if (paused) {
                render_overlay("PAUSED", "P TO RESUME", 0x3F);
                render_present();
            } else {
                render_clear_overlay();
                render_panel(st.score, st.level, st.lines, game_next_type());
                render_present();
                next_drop = now;
            }
            continue;
        }

        if (paused) continue;

        /* Presses act immediately; held keys then auto-repeat like the original. */
        if (key == KEY_SPACE) {
            const piece_t *p = game_current_piece();
            int8_t from = p->y;
            while (game_move(0, 1)) { }
            st.score += (uint24_t)((p->y - from) * 2);
            over = !land_piece(&st);
        } else {
            if (key && input_is_rotate(key)) {
                game_rotate(key == KEY_Z ? -1 : 1);
                refresh_board();
            } else if (key && input_is_move(key)) {
                int8_t dx = key_dx(key);
                if (game_move(dx, key == KEY_DOWN ? 1 : 0)) {
                    if (key == KEY_DOWN) st.score += 1;
                    refresh_board();
                }
            }

            if (repeat) {
                int8_t dx = key_dx(repeat);
                if (dx != 0) {
                    if (game_move(dx, 0)) refresh_board();
                } else if (repeat == KEY_DOWN) {
                    if (game_move(0, 1)) {
                        st.score += 1;
                        refresh_board();
                    }
                }
            }
        }

        if (!over && (int32_t)(now - next_drop) >= 0) {
            next_drop = now + drop_ticks(st.level);
            if (!game_move(0, 1)) over = !land_piece(&st);
            else refresh_board();
        }

        if (!over) continue;

        render_overlay("GAME OVER", "SPACE TO PLAY AGAIN", 0x33);
        render_present();

        for (;;) {
            uint8_t k = input_press();
            if (k == KEY_ESCAPE || k == KEY_Q) {
                quit = true;
                break;
            }
            if (k == KEY_SPACE || k == KEY_ENTER) break;
        }
        if (quit) break;

        new_game(&st, &paused, &next_drop);
        render_chrome();
        render_invalidate_all();
        render_frame();
        render_panel(st.score, st.level, st.lines, game_next_type());
    }

    input_deinit();
    vdp_clear_screen();
    vdp_cursor_enable(true);
    return 0;
}
