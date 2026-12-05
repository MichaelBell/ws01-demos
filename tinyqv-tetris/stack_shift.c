#include "game.h"

#include <peripherals/pwl_synth.h>
#include <peripherals/vga_gfx.h>
#include <string.h>

/* Each VGA framebuffer pixel covers 2x4 output pixels. */
#define TILE_W 12
#define TILE_H 6
#define BOARD_X 56
#define BOARD_Y 8
#define BOARD_W (BOARD_COLS * TILE_W)
#define BOARD_H (BOARD_ROWS * TILE_H)
#define LEFT_X 5
#define RIGHT_X 208

enum { BLACK, IVORY, AQUA, AMBER, LANDING_MARK };

struct screen {
    uint32_t rows[BOARD_ROWS];
    uint16_t ghosts[BOARD_ROWS];
    uint32_t score, lines;
    unsigned level;
    int next;
    enum game_status status;
    bool valid;
};

static const uint16_t digits[10] = {
    075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
};

/* The glyph format follows Breakout's font, with three bits per row. */
static const uint16_t letters[26] = {
    ['A' - 'A'] = 025755, ['B' - 'A'] = 065656, ['C' - 'A'] = 034443, ['D' - 'A'] = 065556,
    ['E' - 'A'] = 074647, ['F' - 'A'] = 074644, ['G' - 'A'] = 034553, ['H' - 'A'] = 055755,
    ['I' - 'A'] = 072227, ['K' - 'A'] = 055655, ['L' - 'A'] = 044447, ['N' - 'A'] = 057755,
    ['O' - 'A'] = 025552, ['P' - 'A'] = 065644, ['R' - 'A'] = 065655, ['S' - 'A'] = 034216,
    ['T' - 'A'] = 072222, ['U' - 'A'] = 055557, ['V' - 'A'] = 055552, ['W' - 'A'] = 055775,
    ['X' - 'A'] = 055255,
};

static void draw_text(uint32_t *fb, const char *text, int x, int y, unsigned colour) {
    for (; *text; text++, x += 8) {
        uint16_t glyph = 0;
        if (*text >= '0' && *text <= '9') glyph = digits[*text - '0'];
        if (*text >= 'A' && *text <= 'Z') glyph = letters[*text - 'A'];
        if (*text == '/') glyph = 011244;

        uint32_t pixels[5];
        unsigned pair = colour | (colour << 2);
        for (int row = 4; row >= 0; row--, glyph >>= 3) {
            uint32_t bits = 0;
            if (glyph & 4) bits |= pair;
            if (glyph & 2) bits |= pair << 4;
            if (glyph & 1) bits |= pair << 8;
            pixels[row] = bits;
        }
        vga_gfx_simple_blit(fb, pixels, x, y, 6, 5);
    }
}

static void draw_number(uint32_t *fb, uint32_t value, int width, int x, int y) {
    static const uint32_t powers[] = {1, 10, 100, 1000, 10000, 100000, 1000000};
    char text[7];
    if (value >= powers[width]) value = powers[width] - 1;
    for (int i = 0; i < width; i++) {
        uint32_t place = powers[width - i - 1];
        char digit = '0';
        while (value >= place) {
            value -= place;
            digit++;
        }
        text[i] = digit;
    }
    text[width] = '\0';
    draw_text(fb, text, x, y, IVORY);
}

static void draw_layout(uint32_t *fb) {
    vga_gfx_clear(BLACK, fb);
    vga_gfx_box(AQUA, fb, BOARD_X - 2, BOARD_Y - 2, BOARD_W + 4, 1);
    vga_gfx_box(AQUA, fb, BOARD_X - 2, BOARD_Y + BOARD_H, BOARD_W + 4, 1);
    vga_gfx_box(AQUA, fb, BOARD_X - 2, BOARD_Y - 1, 2, BOARD_H + 1);
    vga_gfx_box(AQUA, fb, BOARD_X + BOARD_W, BOARD_Y - 1, 2, BOARD_H + 1);

    draw_text(fb, "STACK", LEFT_X, 8, IVORY);
    draw_text(fb, "SHIFT", LEFT_X, 15, AQUA);
    vga_gfx_hline(AMBER, fb, LEFT_X, 25, 38);
    draw_text(fb, "SCORE", LEFT_X, 36, AMBER);
    draw_text(fb, "LINES", LEFT_X, 60, AMBER);
    draw_text(fb, "LEVEL", LEFT_X, 84, AMBER);

    draw_text(fb, "NEXT", RIGHT_X, 8, AMBER);
    vga_gfx_hline(AQUA, fb, RIGHT_X, 16, 44);
    vga_gfx_hline(AQUA, fb, RIGHT_X, 38, 44);
    draw_text(fb, "A/B", RIGHT_X, 49, IVORY);
    draw_text(fb, "TURN", RIGHT_X, 56, AQUA);
    draw_text(fb, "UP", RIGHT_X, 65, IVORY);
    draw_text(fb, "DROP", RIGHT_X, 72, AQUA);
    draw_text(fb, "DOWN", RIGHT_X, 81, IVORY);
    draw_text(fb, "SOFT", RIGHT_X, 88, AQUA);
}

#define SOLID_ROW(colour) (0x55555u * (colour))
#define SOLID_TILE(colour) {SOLID_ROW(colour), SOLID_ROW(colour), SOLID_ROW(colour), SOLID_ROW(colour), SOLID_ROW(colour)}

static const uint32_t tiles[][TILE_H - 1] = {
    [BLACK] = SOLID_TILE(BLACK),
    [IVORY] = SOLID_TILE(IVORY),
    [AQUA] = SOLID_TILE(AQUA),
    [AMBER] = SOLID_TILE(AMBER),
    [LANDING_MARK] = {0, 0, 0, 0x5550, 0},
};

static void draw_board(uint32_t *fb, struct screen *screen, const struct game *game) {
    uint32_t rows[BOARD_ROWS];
    uint16_t ghosts[BOARD_ROWS] = {0};
    memcpy(rows, game->board, sizeof rows);
    if (game->status == PLAYING || game->status == PAUSED) {
        const struct piece *piece = &game->active;
        unsigned cells = piece_cells[piece->kind][piece->rotation];
        uint32_t colour = piece_colour[piece->kind];
        for (int i = 0; i < 4; i++, cells >>= 4) {
            int col = piece->x + (int)(cells & 3);
            int offset = (cells >> 2) & 3;
            ghosts[game->landing_y + offset] |= 1u << col;
            rows[piece->y + offset] |= colour << (2 * col);
        }
    }

    for (int row = 0; row < BOARD_ROWS; row++) {
        uint32_t cells = rows[row];
        uint32_t changed = cells ^ screen->rows[row];
        unsigned marks = ghosts[row];
        unsigned changed_marks = marks ^ screen->ghosts[row];
        if (!changed && !changed_marks) continue;

        int y = BOARD_Y + row * TILE_H;
        int x = BOARD_X + 1;
        while (changed || changed_marks) {
            if ((changed & 3) || (changed_marks & 1)) {
                unsigned tile = cells & 3;
                if (tile == BLACK && (marks & 1)) tile = LANDING_MARK;
                vga_gfx_simple_blit(fb, tiles[tile], x, y, TILE_W - 2, TILE_H - 1);
            }
            cells >>= 2;
            changed >>= 2;
            marks >>= 1;
            changed_marks >>= 1;
            x += TILE_W;
        }
        screen->rows[row] = rows[row];
        screen->ghosts[row] = ghosts[row];
    }
}

static void draw_preview(uint32_t *fb, int kind) {
    vga_gfx_box(BLACK, fb, RIGHT_X + 2, 18, 40, 20);
    if (kind < 0) return;
    unsigned cells = piece_cells[kind][0];
    for (int i = 0; i < 4; i++, cells >>= 4) {
        int x = RIGHT_X + 2 + 10 * (cells & 3);
        int y = 18 + 5 * ((cells >> 2) & 3);
        vga_gfx_box(piece_colour[kind], fb, x, y, 8, 4);
    }
}

static void render(uint32_t *fb, struct screen *screen, const struct game *game) {
    static const char *const status[][2] = {
        [READY] = {"PRESS", "START"},
        [PLAYING] = {"START", "PAUSE"},
        [PAUSED] = {"PAUSED", "START"},
        [GAME_OVER] = {"OVER", "START"},
    };
    int next = game->status == READY || game->status == GAME_OVER ? -1 : game->next;
    draw_board(fb, screen, game);
    if (!screen->valid || screen->next != next) draw_preview(fb, next);
    if (!screen->valid || screen->score != game->score) draw_number(fb, game->score, 6, LEFT_X, 44);
    if (!screen->valid || screen->lines != game->lines) draw_number(fb, game->lines, 4, LEFT_X, 68);
    if (!screen->valid || screen->level != game->level) draw_number(fb, game->level + 1, 2, LEFT_X, 92);
    if (!screen->valid || screen->status != game->status) {
        vga_gfx_box(BLACK, fb, RIGHT_X, 100, 48, 13);
        draw_text(fb, status[game->status][0], RIGHT_X, 100, AMBER);
        draw_text(fb, status[game->status][1], RIGHT_X, 108, IVORY);
    }
    screen->next = next;
    screen->score = game->score;
    screen->lines = game->lines;
    screen->level = game->level;
    screen->status = game->status;
    screen->valid = true;
}

enum { EFFECT_CHANNEL, TUNE_CHANNEL };

struct note {
    uint8_t pitch, octave, frames;
};

static void sound_init(void) {
    pwl_synth_start();
    for (int ch = 0; ch < 4; ch++) pwl_synth_set_amp(ch, 0);
    for (int ch = EFFECT_CHANNEL; ch <= TUNE_CHANNEL; ch++) {
        pwl_synth_set_slope_r(ch, 128);
        pwl_synth_set_slope_f(ch, 128);
        pwl_synth_set_pwm_offset(ch, 0);
        pwl_synth_set_mode(ch, 0);
        pwl_synth_set_sweep_ws(ch, 0);
    }
}

static void play_note(int channel, int pitch, int octave, int volume) {
    pwl_synth_set_sweep_pa(channel, 0);
    pwl_synth_set_amp(channel, 0);
    pwl_synth_play_raw_note(channel, pitch, octave, volume);
    pwl_synth_set_sweep_pa(channel, 10);  /* Let the synth sweep the amplitude down to zero. */
}

static void sound_step(enum game_event event) {
    static const struct note start[] = {{0, 6, 5}, {5, 6, 5}, {9, 6, 12}, {0, 0, 0}};
    static const struct note clear[] = {{2, 6, 4}, {7, 6, 4}, {11, 6, 4}, {2, 7, 10}, {0, 0, 0}};
    static const struct note over[] = {{9, 5, 8}, {5, 5, 8}, {2, 5, 8}, {0, 5, 14}, {0, 0, 0}};
    static const struct note *tune;
    static unsigned frames;

    switch (event) {
    case STARTED:    tune = start; frames = 0; break;
    case CLEARED:    tune = clear; frames = 0; break;
    case TOPPED_OUT: tune = over; frames = 0; break;
    case ROTATED:    play_note(EFFECT_CHANNEL, 3, 6, 18); break;
    case LOCKED:     play_note(EFFECT_CHANNEL, 0, 5, 34); break;
    default: break;
    }
    if (frames) frames--;
    if (tune && frames == 0) {
        if (tune->frames == 0) {
            pwl_synth_set_amp(TUNE_CHANNEL, 0);
            tune = NULL;
        } else {
            play_note(TUNE_CHANNEL, tune->pitch, tune->octave, 42);
            frames = tune->frames;
            tune++;
        }
    }
}

static gamepad_state_t read_buttons(void) {
    gamepad_state_t buttons = {.state = 0};
    if (gamepad_1_present()) buttons.state |= gamepad_1_state().state;
    if (gamepad_2_present()) buttons.state |= gamepad_2_state().state;
    return buttons;
}

static void wait_for_next_frame(void) {
    /* The SDK's wait returns immediately if we are still in the previous blank. */
    unsigned y_high;
    do {
        asm volatile ("lbu %0, 0x203(tp)" : "=r"(y_high));
    } while (y_high == 8);
    vga_gfx_wait_for_vsync();
}

int main(void) {
    static struct game game;
    static struct screen screens[2];
    unsigned back = 1;
    bool pending_flip = false;

    gamepad_enable();
    sound_init();
    vga_gfx_set_colour1(0x3e);  /* Ivory */
    vga_gfx_set_colour2(0x0b);  /* Aqua */
    vga_gfx_set_colour3(0x34);  /* Amber */
    draw_layout(vga_gfx_front_buffer);
    draw_layout(vga_gfx_back_buffer);
    render(vga_gfx_front_buffer, &screens[0], &game);
    render(vga_gfx_back_buffer, &screens[1], &game);
    vga_gfx_start();

    for (;;) {
        wait_for_next_frame();
        if (pending_flip) {
            vga_gfx_flip();
            back ^= 1;
        }

        enum game_event event = game_step(&game, read_buttons());
        sound_step(event);
        pending_flip = event != NO_CHANGE;
        if (pending_flip) render(vga_gfx_back_buffer, &screens[back], &game);
    }
}
