/* Syphon Filter 2: automatic disc change.
 *
 * The campaign is on two discs. When the next level is on the other disc, the game shows "insert disc" and waits for
 * the lid to be opened and closed. This plugin only tells the runtime that the game waits, and for which disc. The
 * runtime then does the same lid cycle as "Insert disc and resume" in the game menu. Nothing is written to the game.
 *
 * The level decides the disc (0x800A4450's callers 0x80029970 and 0x801E5850): levels 8 to 20 and 22 are on Disc 2,
 * all others on Disc 1. 0x800A4450 starts the request and 0x800A41AC runs it once per frame:
 *   0x8011F608  disc in the drive as the game knows it: 0 = Disc 1, 1 = Disc 2, -1 = lid opened, not checked yet
 *   0x8011F994  bit 0 = wanted disc, bit 1 = the disc in the drive was checked and is the wrong one,
 *               bit 2 = the prompt is not drawn yet, bit 3 = the lid was seen open
 * With bit 1 set the game reads nothing more: it only asks the drive for its status until the lid opens, which clears
 * the bit. The prompt runs in two places: the title's sub-state 0xB (after the last Disc 1 mission, and for a loaded
 * save), where the level is the pending one, and game state 0xD (a disc check during play).
 *
 * Without a second disc, or when its file is gone, the prompt stays as it is and the player changes the disc in the
 * game menu. The runtime tries once per request: the request must last until the prompt ends, also while the drive is
 * empty, or a disc that cannot be read would be tried again after every change by hand.
 * SF2_DISC_CHANGE=0 turns the plugin off for a test run. */
#include <stdio.h>
#include <stdlib.h>
#include "mod_plugins.h"
#include "psx_disc_tray.h"

#define SF2_GAME_STATE 0x8011EE90u
#define SF2_STATE_TITLE 4u
#define SF2_STATE_DISC_PROMPT 0xDu
#define SF2_TITLE_SUB 0x80156BDCu
#define SF2_TITLE_SUB_DISC_GATE 0xBu
#define SF2_PENDING_LEVEL 0x801582D4u
#define SF2_LEVEL 0x8012B02Cu
#define SF2_DISC 0x8011F608u
#define SF2_DISC_FLAGS 0x8011F994u
#define SF2_FLAG_DISC2 1u
#define SF2_FLAG_WRONG_DISC 2u
#define SF2_FLAG_NOT_DRAWN 4u
/* Let the prompt stand for half a second, so the player sees what happens. */
#define SF2_PROMPT_VBLANKS 30u

static unsigned s_waited;

static uint32_t level_disc(uint32_t level) {
    return (level >= 8u && level <= 20u) || level == 22u;
}

static int disc_file_exists(int disc) {
    const char* path = psx_disc_tray_disc_path(disc);
    FILE* f = path ? fopen(path, "rb") : NULL;
    if (f)
        fclose(f);
    return f != NULL;
}

static int disc_request(int* ready) {
    const uint32_t state = psx_mod_read_word(SF2_GAME_STATE);
    uint32_t level;
    *ready = 0;
    if (state == SF2_STATE_TITLE && psx_mod_read_word(SF2_TITLE_SUB) == SF2_TITLE_SUB_DISC_GATE)
        level = psx_mod_read_word(SF2_PENDING_LEVEL);
    else if (state == SF2_STATE_DISC_PROMPT)
        level = psx_mod_read_word(SF2_LEVEL) & 0xFFFFu;
    else
        level = 0xFFFFFFFFu;
    const uint32_t flags = psx_mod_read_word(SF2_DISC_FLAGS) & 0xFFu;
    const uint32_t want = flags & SF2_FLAG_DISC2;
    /* The flags keep their last value after the prompt ends, so they count only when they ask for the disc of this
     * level. The disc count is 0 in a session with one disc. */
    if (level == 0xFFFFFFFFu || !psx_disc_tray_disc_count() || want != level_disc(level) ||
        (psx_mod_read_word(SF2_DISC) & 0xFFu) == want) {
        s_waited = 0;
        return 0;
    }
    if (!(flags & SF2_FLAG_WRONG_DISC) || (flags & SF2_FLAG_NOT_DRAWN) || psx_mod_cd_busy())
        s_waited = 0;
    else if (s_waited <= SF2_PROMPT_VBLANKS)
        s_waited++;
    /* One VBlank only: the file check must not run at every VBlank while the prompt stands. */
    *ready = s_waited == SF2_PROMPT_VBLANKS && disc_file_exists((int)want + 1);
    return (int)want + 1;
}

static void sf2_disc_change_activate(void) {
    const char* e = getenv("SF2_DISC_CHANGE");
    s_waited = 0;
    if (!e || e[0] != '0')
        psx_mod_set_disc_request_provider(disc_request);
}

PSX_MOD_CONSTRUCTOR(sf2_register_disc_change) {
    (void)psx_mod_register_activation_plugin("sf2.automatic-disc-change", sf2_disc_change_activate);
}
