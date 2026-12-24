/* Syphon Filter 2: widescreen view.
 *
 * Port of Syphon Filter 3's sf3_widescreen.c (same Eidetic engine). Every site below was found in SF2 by instruction
 * pattern, not by SF3 address, and each hook is registered on its exact instruction word, so a different disc
 * fails loudly instead of patching the wrong code. Evidence: analysis/research/render/report.md (local).
 *
 * Widescreen is mod-owned in PSXRecomp: the package's "aspect" option (launcher: Mods > Widescreen > Aspect ratio,
 * "4_3", "16_9" or "fit") selects the display aspect at activation. Fit to window starts at 16:9 and follows the
 * window from 4:3 up to 21:9. SF2_WIDESCREEN ("16:9", "21:9", "4:3", or "fit") overrides the option for a test run;
 * any aspect is capped at 21:9. 4:3 keeps the original view, and every hook adds a margin of 0 there.
 * The rest is configuration in game.toml: [widescreen] gte_game_mode classifies 3D gameplay frames (menus,
 * briefings and FMV stay 4:3) and [widescreen.cull] slti_sites widens the character renderers' small-triangle keep
 * tests (slti at,t6,0xc3 at 0x8001B198 and 0x8001B944).
 * Each hook counts its calls (debug server: mod_counters, "sf2.widescreen.*").
 *
 * The code is shared by SF1, SF2 and SF3: port-common/sf-engine/sf_widescreen.c. This file holds SF2's sites.
 *
 * World renderer (0x8001DA48), per call: the per-vertex off-screen bound is computed from GTE H (X = H*192/38 or
 * H*a1/38, capped at 0x3FF; Y = H*120/38) and stored as one word, X in the low half, to scratchpad 0x1F8003A0 by
 * `sw t2,0x3A0(v1)` at 0x8001DBE8. Its only reader is `lh a3,0x3A0(v1)` at 0x8001E294, which flags a vertex when
 * |SX| > bound; a polygon whose vertices are all flagged is dropped (0x8001E60C). SF3 tests an immediate
 * (addiu a3,zero,0xc8); SF2 has none, so the stored X half is widened by the revealed margin, keeping the game's
 * own 0x3FF cap.
 * Per-cell test: $a1 comes from `mflo $a1` at 0x8001DC20 (H and the caller's size). SF3: 0x8001E254, same word.
 * Three copies of the object/section origin test (0x8001AA5C, 0x80018868, 0x80099EF0): RTPS the origin, keep it
 * while 0 < SZ <= $a0 and |SX| < $a1, where $a1 is the caller's half-width (200, 240, 205, 400, 140, 150...); the
 * hook is on the compare (sub $t2,$t2,$a1).
 * Size test of a big polygon (0x8001F498, called from the world renderer at 0x8001EB48 and the subdividers):
 * t6 = min SX - 192 (bgtz at 0x8001F600) or max SX + 192 (bltz at 0x8001F608) (SF3: Tokyo hotel wedge).
 * Side fill: psxrecomp abf530e4c (same option as SF3). 21:9 cap as in SF3 (9c322ce649). The letterbox quads sit at
 * the centred draw offset (192,120). */
#include "mod_plugins.h"
#include "sf_widescreen.h"

static const uint32_t k_origin_test_pcs[] = { 0x8001AAB4u, 0x800188C0u, 0x80099F48u };

static const sf_widescreen_config k_sf2_widescreen = {
    .id = "sf2.widescreen",
    .counter_prefix = "sf2.widescreen",
    .env_aspect = "SF2_WIDESCREEN",
    .env_side_fill = "SF2_SIDE_FILL",
    .env_movie_fit = "SF2_MOVIE_FIT",
    .vertex_bound = {0x8001DBE8u, 0xAC6A03A0u},   /* sw $t2, 0x3A0($v1) */
    .vertex_bound_reg = 10,                       /* $t2 */
    .vertex_bound_cap = 0x3FFu,
    .cell_bound = {0x8001DC24u, 0x3C028012u},     /* lui $v0, 0x8012 */
    .half_width_reg = 5,                          /* $a1 */
    .size_right = {0x8001F600u, 0x1DC00009u},     /* bgtz $t6, +9 */
    .size_left = {0x8001F608u, 0x05C00007u},      /* bltz $t6, +7 */
    .size_reg = 14,                               /* $t6 */
    .origin_test_pcs = k_origin_test_pcs,
    .origin_test_count = sizeof k_origin_test_pcs / sizeof k_origin_test_pcs[0],
    .origin_test_word = 0x01455022u,              /* sub $t2, $t2, $a1 */
};

PSX_MOD_CONSTRUCTOR(sf2_register_widescreen) { sf_widescreen_register(&k_sf2_widescreen); }
