#ifndef RENDER_H
#define RENDER_H

#include <stdint.h>
#include <stdbool.h>
#include "tetris.h"

#define CELL 10

void render_init(void);
void render_begin_game(void);
void render_chrome(void);
void render_present(void);
void render_panel_chrome(void);
void render_frame(void);
void render_flash_rows(int rows);
void render_invalidate_all(void);
void render_panel(uint24_t score, uint16_t level, uint16_t lines, uint8_t next);
void render_text(int x, int y, const char *s, uint8_t colour);
void render_overlay(const char *title, const char *sub, uint8_t accent);
void render_clear_overlay(void);

#endif
