#include <stdlib.h>
#include "tetris.h"

uint8_t board[BOARD_H][BOARD_W];
uint8_t game_full_rows[4];

/* Each tetromino lives in a 4x4 box, bit index = row * 4 + col. */
static const uint16_t shapes[PIECE_COUNT] = {
    0x00F0, /* I: .... / #### / .... / .... */
    0x0330, /* O: .##. / .##. / .... / .... */
    0x0072, /* T: .#.. / ###. / .... / .... */
    0x0036, /* S: .##. / ##.. / .... / .... */
    0x0063, /* Z: ##.. / .##. / .... / .... */
    0x0071, /* J: #... / ###. / .... / .... */
    0x0074  /* L: ..#. / ###. / .... / .... */
};

/* The board stores the piece type + 1 per cell so the renderer owns colours. */
static piece_t current;
static uint8_t next_type;
static uint8_t bag[7];
static uint8_t bag_idx = 7;

const piece_t *game_current_piece(void) { return &current; }
uint8_t game_next_type(void) { return next_type; }

static uint16_t mask_for(uint8_t type, uint8_t rot) {
    uint16_t m = shapes[type & 7];
    while (rot-- & 3) {
        uint16_t n = 0;
        for (uint8_t r = 0; r < 4; r++)
            for (uint8_t c = 0; c < 4; c++)
                if (m & (1u << (r * 4 + c)))
                    n |= (uint16_t)(1u << (c * 4 + (3 - r)));
        m = n;
    }
    return m;
}

bool game_piece_bit(uint8_t type, uint8_t rot, uint8_t row, uint8_t col) {
    return (mask_for(type, rot) >> (row * 4 + col)) & 1;
}

static uint8_t random_piece(void) {
    if (bag_idx >= 7) {
        for (uint8_t i = 0; i < 7; i++) bag[i] = i;
        for (uint8_t i = 6; i > 0; i--) {
            uint8_t j = (uint8_t)(rand() % (i + 1));
            uint8_t t = bag[i];
            bag[i] = bag[j];
            bag[j] = t;
        }
        bag_idx = 0;
    }
    return bag[bag_idx++];
}

static bool collides_at(int8_t px, int8_t py, uint8_t rot, uint8_t type) {
    uint16_t m = mask_for(type, rot);
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (!(m & (1u << (r * 4 + c)))) continue;
            int x = px + c;
            int y = py + r;
            if (x < 0 || x >= BOARD_W || y >= BOARD_H) return true;
            if (y >= 0 && board[y][x]) return true;
        }
    }
    return false;
}

void game_reset(void) {
    for (uint8_t r = 0; r < BOARD_H; r++)
        for (uint8_t c = 0; c < BOARD_W; c++)
            board[r][c] = 0;
    bag_idx = 7;
    next_type = random_piece();
    current.x = 3;
    current.y = 0;
    current.rot = 0;
    current.type = random_piece();
}

bool game_spawn_next(void) {
    current.type = next_type;
    next_type = random_piece();
    current.x = 3;
    current.y = 0;
    current.rot = 0;
    return !collides_at(current.x, current.y, current.rot, current.type);
}

bool game_move(int8_t dx, int8_t dy) {
    if (collides_at((int8_t)(current.x + dx), (int8_t)(current.y + dy), current.rot, current.type))
        return false;
    current.x = (int8_t)(current.x + dx);
    current.y = (int8_t)(current.y + dy);
    return true;
}

void game_rotate(int8_t dir) {
    static const int8_t kicks[8][2] = {
        { 0, 0 }, { -1, 0 }, { 1, 0 }, { -2, 0 }, { 2, 0 }, { 0, -1 }, { -1, -1 }, { 1, -1 }
    };
    uint8_t rot = (uint8_t)((current.rot + (dir > 0 ? 1 : 3)) & 3);
    for (uint8_t i = 0; i < 8; i++) {
        int8_t nx = (int8_t)(current.x + kicks[i][0]);
        int8_t ny = (int8_t)(current.y + kicks[i][1]);
        if (!collides_at(nx, ny, rot, current.type)) {
            current.x = nx;
            current.y = ny;
            current.rot = rot;
            return;
        }
    }
}

int game_ghost_y(void) {
    int8_t y = current.y;
    while (!collides_at(current.x, (int8_t)(y + 1), current.rot, current.type)) y++;
    return y;
}

static bool row_full(int8_t row) {
    for (uint8_t c = 0; c < BOARD_W; c++)
        if (!board[row][c]) return false;
    return true;
}

int game_lock(void) {
    uint16_t m = mask_for(current.type, current.rot);
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (!(m & (1u << (r * 4 + c)))) continue;
            int x = current.x + c;
            int y = current.y + r;
            if (y >= 0 && y < BOARD_H && x >= 0 && x < BOARD_W)
                board[y][x] = (uint8_t)((current.type & 7) + 1);
        }
    }

    int n = 0;
    for (int8_t r = 0; r < BOARD_H; r++) {
        if (row_full(r) && n < 4) game_full_rows[n++] = (uint8_t)r;
    }
    return n;
}

void game_collapse(int rows) {
    if (rows <= 0) return;

    int8_t dst = BOARD_H - 1;
    for (int8_t src = BOARD_H - 1; src >= 0; src--) {
        bool full = false;
        for (int i = 0; i < rows; i++)
            if (game_full_rows[i] == (uint8_t)src) { full = true; break; }
        if (full) continue;

        if (dst != src) {
            for (uint8_t c = 0; c < BOARD_W; c++) board[dst][c] = board[src][c];
        }
        dst--;
    }
    for (int8_t r = dst; r >= 0; r--)
        for (uint8_t c = 0; c < BOARD_W; c++)
            board[r][c] = 0;
}
