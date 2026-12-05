#pragma once

#include <gamepad.h>

#define BOARD_COLS 12
#define BOARD_ROWS 18
#define PIECE_COUNT 7

enum game_status { READY, PLAYING, PAUSED, GAME_OVER };
enum game_event { NO_CHANGE, REDRAW, STARTED, ROTATED, LOCKED, CLEARED, TOPPED_OUT };

struct piece {
    int x, y, kind, rotation;
};

struct game {
    uint32_t board[BOARD_ROWS];  /* Two bits per cell, with the left column in bits 1:0. */
    struct piece active;
    int landing_y, next;
    uint32_t score, lines;
    unsigned level;
    enum game_status status;

    uint32_t rng;
    uint8_t bag[PIECE_COUNT];
    unsigned bag_left;
    uint16_t held;
    int horizontal, repeat_frames, fall_frames, lock_frames;
};

/* Four packed (y << 2) | x cell coordinates per orientation. */
extern const uint16_t piece_cells[PIECE_COUNT][4];
extern const uint8_t piece_colour[PIECE_COUNT];

enum game_event game_step(struct game *game, gamepad_state_t buttons);
