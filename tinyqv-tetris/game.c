#include "game.h"

#include <string.h>

#define LOW_CELL_BITS (0x55555555u >> (32 - 2 * BOARD_COLS))
#define MAX_SCORE 999999u
#define LOCK_FRAMES 24

enum { BAR, SQUARE, TEE, LEFT_HOOK, RIGHT_HOOK, RIGHT_ZIGZAG, LEFT_ZIGZAG };

const uint16_t piece_cells[PIECE_COUNT][4] = {
    [BAR]          = {0x4567, 0x26ae, 0x89ab, 0x159d},
    [SQUARE]       = {0x1256, 0x1256, 0x1256, 0x1256},
    [TEE]          = {0x1456, 0x1569, 0x4569, 0x1459},
    [LEFT_HOOK]    = {0x0456, 0x1259, 0x456a, 0x1589},
    [RIGHT_HOOK]   = {0x2456, 0x159a, 0x4568, 0x0159},
    [RIGHT_ZIGZAG] = {0x1245, 0x156a, 0x5689, 0x0459},
    [LEFT_ZIGZAG]  = {0x0156, 0x2569, 0x459a, 0x1458},
};

const uint8_t piece_colour[PIECE_COUNT] = {2, 3, 1, 3, 2, 1, 3};

static const uint8_t gravity_frames[] = {48, 40, 33, 27, 22, 18, 15, 12, 10, 9, 8, 7, 6, 5, 4, 3};

static uint32_t random_word(struct game *game) {
    uint32_t x = game->rng ? game->rng : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return game->rng = x;
}

static int take_piece(struct game *game) {
    if (game->bag_left == 0) {
        for (unsigned i = 0; i < PIECE_COUNT; i++) game->bag[i] = i;
        for (unsigned i = PIECE_COUNT - 1; i > 0; i--) {
            unsigned j = random_word(game) % (i + 1);
            uint8_t piece = game->bag[i];
            game->bag[i] = game->bag[j];
            game->bag[j] = piece;
        }
        game->bag_left = PIECE_COUNT;
    }
    return game->bag[--game->bag_left];
}

static bool fits(const struct game *game, int x, int y, unsigned cells) {
    for (int i = 0; i < 4; i++, cells >>= 4) {
        unsigned col = x + (int)(cells & 3);
        unsigned row = y + (int)((cells >> 2) & 3);
        if (col >= BOARD_COLS || row >= BOARD_ROWS || (game->board[row] >> (2 * col) & 3))
            return false;
    }
    return true;
}

static unsigned active_cells(const struct game *game) {
    return piece_cells[game->active.kind][game->active.rotation];
}

static void find_landing(struct game *game) {
    unsigned cells = active_cells(game);
    int y = game->active.y;
    while (fits(game, game->active.x, y + 1, cells)) y++;
    game->landing_y = y;
}

static bool spawn(struct game *game) {
    game->active = (struct piece){.x = BOARD_COLS / 2 - 2, .kind = game->next};
    game->next = take_piece(game);
    game->fall_frames = game->lock_frames = 0;
    if (!fits(game, game->active.x, game->active.y, active_cells(game))) {
        game->status = GAME_OVER;
        return false;
    }
    find_landing(game);
    return true;
}

static void start_game(struct game *game) {
    memset(game->board, 0, sizeof game->board);
    game->score = game->lines = game->level = 0;
    game->horizontal = 0;
    game->bag_left = 0;
    game->next = take_piece(game);
    game->status = PLAYING;
    spawn(game);
}

static void add_score(struct game *game, unsigned points) {
    game->score += points;
    if (game->score > MAX_SCORE) game->score = MAX_SCORE;
}

static enum game_event lock_piece(struct game *game) {
    unsigned cells = active_cells(game);
    uint32_t colour = piece_colour[game->active.kind];
    for (int i = 0; i < 4; i++, cells >>= 4) {
        int col = game->active.x + (int)(cells & 3);
        int row = game->active.y + (int)((cells >> 2) & 3);
        game->board[row] |= colour << (2 * col);
    }

    int dest = BOARD_ROWS - 1;
    for (int src = dest; src >= 0; src--) {
        uint32_t row = game->board[src];
        if (((row | (row >> 1)) & LOW_CELL_BITS) != LOW_CELL_BITS)
            game->board[dest--] = row;
    }
    unsigned cleared = dest + 1;
    while (dest >= 0) game->board[dest--] = 0;

    if (cleared) {
        static const uint16_t points[] = {0, 100, 260, 500, 850};
        add_score(game, points[cleared] * (game->level + 1));
        game->lines += cleared;
        unsigned level = game->lines >> 3;
        unsigned max_level = sizeof gravity_frames - 1;
        game->level = level < max_level ? level : max_level;
    }

    if (!spawn(game)) return TOPPED_OUT;
    return cleared ? CLEARED : LOCKED;
}

static bool rotate(struct game *game, int direction) {
    static const int8_t kicks[][2] = {{0, 0}, {-1, 0}, {1, 0}, {-2, 0}, {2, 0},
                                     {0, -1}, {-1, -1}, {1, -1}, {0, -2}};
    struct piece *piece = &game->active;
    if (piece->kind == SQUARE) return false;
    unsigned rotation = (piece->rotation + direction + 4) & 3;
    unsigned cells = piece_cells[piece->kind][rotation];
    for (unsigned i = 0; i < sizeof kicks / sizeof kicks[0]; i++) {
        int x = piece->x + kicks[i][0];
        int y = piece->y + kicks[i][1];
        if (fits(game, x, y, cells)) {
            piece->x = x;
            piece->y = y;
            piece->rotation = rotation;
            return true;
        }
    }
    return false;
}

enum game_event game_step(struct game *game, gamepad_state_t buttons) {
    gamepad_state_t pressed = {.state = buttons.state & ~game->held};
    game->held = buttons.state;

    if (game->status == READY || game->status == GAME_OVER) {
        random_word(game);  /* Mix the number of frames before the player's start press. */
        if (!pressed.start && !pressed.a) return NO_CHANGE;
        start_game(game);
        return STARTED;
    }
    if (pressed.start) {
        game->status = game->status == PAUSED ? PLAYING : PAUSED;
        game->horizontal = 0;
        return REDRAW;
    }
    if (game->status == PAUSED) return NO_CHANGE;

    struct piece *piece = &game->active;
    enum game_event event = NO_CHANGE;
    int direction = (int)buttons.right - (int)buttons.left;
    bool direction_changed = direction != game->horizontal;
    game->horizontal = direction;
    if (direction && (direction_changed || --game->repeat_frames == 0)) {
        game->repeat_frames = direction_changed ? 10 : 3;
        if (fits(game, piece->x + direction, piece->y, active_cells(game))) {
            piece->x += direction;
            event = REDRAW;
        }
    }

    int turn = (int)pressed.a - (int)pressed.b;
    if (turn && rotate(game, turn)) event = ROTATED;
    if (event != NO_CHANGE) find_landing(game);

    if (pressed.up) {
        add_score(game, 2 * (game->landing_y - piece->y));
        piece->y = game->landing_y;
        return lock_piece(game);
    }

    int interval = buttons.down ? 2 : gravity_frames[game->level];
    if (++game->fall_frames >= interval || pressed.down) {
        game->fall_frames = 0;
        if (piece->y < game->landing_y) {
            piece->y++;
            if (buttons.down) add_score(game, 1);
            if (event == NO_CHANGE) event = REDRAW;
        }
    }

    if (piece->y < game->landing_y) {
        game->lock_frames = 0;
    } else if (++game->lock_frames >= LOCK_FRAMES) {
        return lock_piece(game);
    }
    return event;
}
