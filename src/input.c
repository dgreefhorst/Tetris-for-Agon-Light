#include <stdbool.h>
#include <agon/mos.h>
#include <agon/keyboard.h>
#include <agon/timer.h>
#include "input.h"

/*
 * The key sysvars (vkeycode/vkeydown) are not usable for edge detection on
 * every VDP, so input comes from the MOS keyboard event buffer instead: it
 * delivers one packet per key transition with an explicit isdown flag.
 */

#define KBUF_LEN 24

/* Two keys held at once is plenty (rotate while sliding). */
#define MAX_HELD 4

#define REPEAT_DELAY 18 /* ~180ms before auto-repeat starts */
#define REPEAT_RATE   6 /* ~60ms between repeats */
#define STALE_TICKS 60  /* forget a key whose release packet never arrived */

typedef struct {
    uint8_t key;
    uint8_t ascii;
    bool down;
    uint32_t next_repeat;
    uint32_t last_seen;
} held_t;

static held_t held[MAX_HELD];
static uint8_t pending;

/*
 * The emulator can queue a key packet while booting, which would immediately
 * dismiss the title screen. Presses in the first moments after start-up are
 * ignored; this is time based so a missing key-up can never lock input out.
 */
static uint32_t live_after;

#define WARMUP_CENTISECONDS 60

static int find_held(uint8_t vkey, uint8_t ascii) {
    for (int i = 0; i < MAX_HELD; i++)
        if (held[i].down && held[i].key == vkey && held[i].ascii == ascii) return i;
    return -1;
}

static int free_slot(void) {
    for (int i = 0; i < MAX_HELD; i++)
        if (!held[i].down) return i;
    return -1;
}

void input_init(void) {
    kbuf_init(KBUF_LEN);
    /* Packets queued during boot must not count as a key press. */
    kbuf_clear();
    pending = KEY_NONE;
    live_after = sys_vars->time + WARMUP_CENTISECONDS;

    for (int i = 0; i < MAX_HELD; i++) {
        held[i].key = 0;
        held[i].ascii = 0;
        held[i].down = false;
        held[i].next_repeat = 0;
        held[i].last_seen = 0;
    }
}

void input_deinit(void) {
    kbuf_deinit();
}

/*
 * Drain the event queue. Every key-down is queued, so a burst of fast taps is
 * not lost the way a sampled sysvar would lose it.
 */
static void pump(void) {
    uint32_t now = sys_vars->time;

    for (int n = 0; n < 8; n++) {
        struct keyboard_event_t e;
        if (!kbuf_poll_event(&e)) break;

        uint8_t vkey = e.vkey;
        if (vkey == 0 && e.ascii) vkey = e.ascii;

        if (e.isdown) {
            if ((int32_t)(sys_vars->time - live_after) < 0) continue;
            int slot = find_held(vkey, e.ascii);
            if (slot < 0) slot = free_slot();
            if (slot < 0) continue;

            /* A repeat key-down still counts as a fresh press: release packets
               can arrive late, and a swallowed tap feels broken to the player. */
            held[slot].key = vkey;
            held[slot].ascii = e.ascii;
            held[slot].down = true;
            held[slot].last_seen = now;
            held[slot].next_repeat = now + REPEAT_DELAY;
            pending = vkey;
        } else {
            int slot = find_held(vkey, e.ascii);
            if (slot >= 0) held[slot].down = false;
        }
    }

    /* Safety net: a lost release packet would otherwise repeat forever. */
    for (int i = 0; i < MAX_HELD; i++)
        if (held[i].down && (int32_t)(now - held[i].last_seen) > STALE_TICKS)
            held[i].down = false;
}

uint8_t input_press(void) {
    pump();

    uint8_t key = pending;
    pending = KEY_NONE;
    return key;
}

uint8_t input_repeat(void) {
    pump();

    uint32_t now = sys_vars->time;
    for (int i = 0; i < MAX_HELD; i++) {
        if (!held[i].down) continue;
        if (!input_is_move(held[i].key) && !input_is_rotate(held[i].key)) continue;
        if ((int32_t)(now - held[i].next_repeat) < 0) continue;

        held[i].next_repeat = now + REPEAT_RATE;
        held[i].last_seen = now;
        return held[i].key;
    }
    return KEY_NONE;
}

bool input_is_move(uint8_t key) {
    return key == KEY_LEFT || key == KEY_RIGHT || key == KEY_DOWN ||
           key == KEY_KP_4 || key == KEY_KP_6;
}

bool input_is_rotate(uint8_t key) {
    return key == KEY_UP || key == KEY_X || key == KEY_Z;
}
