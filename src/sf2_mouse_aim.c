/* Syphon Filter 2: optional mouse aim (port of Syphon Filter 3's sf3_mouse_aim.c).
 *
 * The mouse's relative motion (framework local mouse input, recorded in input schedules and replays) is added to
 * the game's own aim angles where the game updates them, once per game update, with the leftover fraction carried.
 * Off by default (Mods > Mouse Aim); SF2_MOUSE_AIM=1 / 0 overrides the launcher switch for a test run.
 *
 * Both sites are in the player aim update (SF2 0x80053664, SF3 0x80054BC4), found by the SF3 instruction words: the
 * four loads from t1 occur 3 times in each EXE, and the function holding them has the same 210 instructions in both
 * games except jump targets, one call and the record offsets it loads s0/s1 from (0xDC/0xE0, SF3 0xF4/0xF8). Its only
 * caller (jal at 0x80053548, a0 = player, a1 = sp+0x10, SF3 0x80054AA8) is the same code too.
 *   0x80053770 lw v0,0(t1) (8D220000)   SF3 0x80054CD0  aiming update: t1 = caller's aim vector (sp+0x68 here),
 *                                        word 0 pitch, word 4 yaw, in 4096ths of a turn.
 *   0x800539D0 lw v0,0x10(sp) (8FA20010) SF3 0x80054F30  walking update: adds the same vector to the heading.
 *   Return address 0x80053550 (SF3 0x80054AB0). Game state 0x8011EE90, transition 0x8011EE94 and view controllers
 *   0x8011F5D0 as in sf2_right_stick_camera.c; player 1 raw pad 0x801231CC (SF3 0x8012622C). Player pointer table
 *   0x8012A650 (SF3 0x8012D890): the store after the 0x2E0-byte allocation (0x8004F6EC, SF3 0x80050C4C), entries
 *   0x55C bytes apart (SF3 0x594); the actor goes to player +4 in both games.
 * The code is shared with Syphon Filter 3: port-common/sf-engine/sf_mouse_aim.c; this file holds SF2's values.
 * Debug server: mod_cmd sf2_mouse_aim [on|off|<cursor>] (state, then the aim trace rows from cursor). */
#include "mod_plugins.h"
#include "sf_mouse_aim.h"

static const sf_mouse_aim_config k_sf2_mouse_aim = {
    .id = "sf2.mouse-aim",
    .package = "sf2.enhancement.mouse-aim",
    .command = "sf2_mouse_aim",
    .env_override = "SF2_MOUSE_AIM",
    /* Schema 1 = SF3's schema 2 (SF2 never had SF3's older one). */
    .snapshot_schema = 1,
    .legacy_schema = 0,
    .game_state = 0x8011EE90u,       /* SF3 0x80121B88 */
    .state_transition = 0x8011EE94u, /* SF3 0x80121B8C */
    .second_view = 0x8011F5D0u + 4,  /* view controllers 0x8011F5D0 (SF3 0x80122320), second entry */
    .player_one = 0x8012A650u,       /* SF3 0x8012D890 */
    .player_buttons = 0x801231CCu + 2, /* player 1 raw pad 0x801231CC (SF3 0x8012622C), buttons halfword */
    .aim_pc = 0x80053770u,           /* SF3 0x80054CD0 */
    .aim_word = 0x8D220000u,         /* lw v0,0(t1) */
    .walk_pc = 0x800539D0u,          /* SF3 0x80054F30 */
    .walk_word = 0x8FA20010u,        /* lw v0,0x10(sp) */
    .call_return_pc = 0x80053550u,   /* SF3 0x80054AB0 */
    .player_reg = 16,                /* s0 = player */
    .vector_reg = 9,                 /* t1 = aim vector */
    .controller_reg = 17,            /* s1 = camera controller (trace only) */
    .vector_sp_offset = 0x68,
    .player_actor = 0x4,
    .player_yaw = 0x220,
    .player_pitch = 0x224,
    .player_aim_mode = 0x24C,
    .actor_health_block = 0x18,
    .health = 0x8,
    .aim_mode_lo = 2, .aim_mode_hi = 3,     /* aiming */
    .handoff_mode_lo = 4, .handoff_mode_hi = 5, /* L1 held: first-person aim starts */
    .controller_profile = 0xA4,
    .profile_view_pitch = 0x918,
    .profile_view_yaw = 0x91C,
};

PSX_MOD_CONSTRUCTOR(sf2_register_mouse_aim) {
    sf_mouse_aim_register(&k_sf2_mouse_aim);
}
