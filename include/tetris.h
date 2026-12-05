#ifndef TETRIS_H
#define TETRIS_H

#include <stdint.h>
#include <stdbool.h>

#define BOARD_W 10
#define BOARD_H 20

enum piece_type { PIECE_I = 0, PIECE_O, PIECE_T, PIECE_S, PIECE_Z, PIECE_J, PIECE_L, PIECE_COUNT };

typedef struct {
    int8_t x;
    int8_t y;
    uint8_t rot;
    uint8_t type;
} piece_t;

/* Board holds piece type + 1 per occupied cell, 0 means empty. */
extern uint8_t board[BOARD_H][BOARD_W];
extern uint8_t game_full_rows[4];

void game_reset(void);
bool game_spawn_next(void);
void game_rotate(int8_t dir);
bool game_move(int8_t dx, int8_t dy);
int game_lock(void);
void game_collapse(int rows);
int game_ghost_y(void);
const piece_t *game_current_piece(void);
uint8_t game_next_type(void);
bool game_piece_bit(uint8_t type, uint8_t rot, uint8_t row, uint8_t col);

#endif
