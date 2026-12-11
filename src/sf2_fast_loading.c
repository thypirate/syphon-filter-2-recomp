/* Syphon Filter 2: fast mission loads (port of Syphon Filter 3's sf3_fast_loading.c).
 *
 * The mission briefing screen is the level load: game state 1 shows the briefing text with its progress bar while
 * the CD reads the level, then state 8 ("Press X to continue") waits for Cross. A Mission Failed retry reloads the
 * level in state 1 too (black screen, no briefing). Only wall-clock pacing changes: every guest frame, CD deadline
 * and interrupt is the same as at normal speed, so the game sees exactly the same load. A faster emulated drive is
 * not used: this engine gets slower or hangs with one (SF3).
 *
 * 0x8011EE90 is the game-state word (gp+0x22C; its only writer is the setter 0x8002B9A8; debug-server write traces
 * from boot): 1 = level load. Unlike SF3, SF2's drive is not in XA mode during this load (mode 0xA0), so the
 * framework's generic detector can also see it; the predicate keeps the whole load in the window, also across the
 * gaps between its reads.
 *
 * Before the level-intro movie the game also waits in state 9 (asynchronous overlay load, MOVIE.OVL) for 87 frames
 * with a black, silent screen. State 9 is also how the pause menu loads MENU.OVL, so only a state 9 pushed over 0xC
 * (level-intro movie) counts: the state stack (depth 0x8011EE8C, top at 0x8010C5E4 + 4 * depth; push 0x8002BC44, pop
 * 0x8002BC80) reads [0, 0xC, 9] there and [0, 9] in the pause menu (debug-server reads, 2026-12-11).
 *
 * SF2_FAST_LOADING=0 turns it off for a test run; SF2_FAST_LOADING_OVERLAY=0 leaves the state-9 wait at normal speed
 * (the SF3 rule alone). Test aid: mod_cmd sf2_fastload lists the last game-state changes
 * (vblank, state, host ms since activation), so load times can be read after a run without polling during it. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "mod_plugins.h"

#define SF2_GAME_STATE 0x8011EE90u
#define SF2_STATE_LEVEL_LOAD 1u
#define SF2_STATE_OVERLAY_LOAD 9u
#define SF2_STATE_INTRO_MOVIE 0xCu
#define SF2_STATE_DEPTH 0x8011EE8Cu
#define SF2_STATE_STACK 0x8010C5E4u

static int s_overlay = 1;

static int sf2_level_load(void) {
    const uint32_t st = psx_mod_read_word(SF2_GAME_STATE);
    if (st == SF2_STATE_LEVEL_LOAD)
        return psx_mod_cd_busy();
    if (st == SF2_STATE_OVERLAY_LOAD && s_overlay) {
        const uint32_t depth = psx_mod_read_word(SF2_STATE_DEPTH);
        return depth >= 1u && depth <= 16u &&
               psx_mod_read_word(SF2_STATE_STACK + 4u * depth) == SF2_STATE_OVERLAY_LOAD &&
               psx_mod_read_word(SF2_STATE_STACK + 4u * (depth - 1u)) == SF2_STATE_INTRO_MOVIE;
    }
    return 0;
}

/* State-change log for tests (written on the emulation thread, read on the debug-server thread; a torn read only
 * garbles one test reply). */
#define LOG_N 32u
static struct { uint32_t vbl, state, ms; } s_log[LOG_N];
static volatile uint32_t s_log_n, s_vbl;
static uint32_t s_last = 0xFFFFFFFFu;
static double s_t0;

static double now_ms(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static void vblank(void) {
    s_vbl++;
    const uint32_t st = psx_mod_read_word(SF2_GAME_STATE);
    if (st == s_last)
        return;
    s_last = st;
    const uint32_t i = s_log_n % LOG_N;
    s_log[i].vbl = s_vbl;
    s_log[i].state = st;
    s_log[i].ms = (uint32_t)(now_ms() - s_t0);
    s_log_n++;
}

static int command(const char* args, char* reply, int cap) {
    (void)args;
    int n = snprintf(reply, (size_t)cap, "vbl=%u n=%u log=", s_vbl, s_log_n);
    const uint32_t total = s_log_n, first = total > LOG_N ? total - LOG_N : 0;
    for (uint32_t k = first; k < total && n > 0 && n < cap; k++) {
        const uint32_t i = k % LOG_N;
        n += snprintf(reply + n, (size_t)(cap - n), "%u:%u:%u ", s_log[i].vbl, s_log[i].state, s_log[i].ms);
    }
    return 0;
}

static void sf2_fast_loading_activate(void) {
    s_t0 = now_ms();
    s_vbl = s_log_n = 0;
    s_last = 0xFFFFFFFFu;
    const char* e = getenv("SF2_FAST_LOADING");
    if (e && e[0] == '0')
        return;
    const char* o = getenv("SF2_FAST_LOADING_OVERLAY");
    s_overlay = !o || o[0] != '0';
    /* 64x is past what any host reaches; the host is the limit. The runtime speeds a load up only while the game is
     * silent, so sounds and music that play during a load play as on the original. */
    if (psx_mod_set_load_acceleration(64u, 0u))
        psx_mod_set_load_predicate(sf2_level_load);
}

PSX_MOD_CONSTRUCTOR(sf2_register_fast_loading) {
    (void)psx_mod_register_activation_plugin("sf2.fast-loading", sf2_fast_loading_activate);
    (void)psx_mod_register_vblank_plugin("sf2.fast-loading", vblank);
    (void)psx_mod_register_command("sf2_fastload", command);
}
