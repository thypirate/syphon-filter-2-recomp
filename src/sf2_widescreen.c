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
 * Each hook counts its calls (debug server: mod_counters, "sf2.widescreen.*"). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mod_plugins.h"
#include "cpu_state.h"

/* World renderer (0x8001DA48), per call: the per-vertex off-screen bound is computed from GTE H (X = H*192/38 or
 * H*a1/38, capped at 0x3FF; Y = H*120/38) and stored as one word, X in the low half, to scratchpad 0x1F8003A0 by
 * `sw t2,0x3A0(v1)` at 0x8001DBE8. Its only reader is `lh a3,0x3A0(v1)` at 0x8001E294, which flags a vertex when
 * |SX| > bound; a polygon whose vertices are all flagged is dropped (0x8001E60C). SF3 tests an immediate
 * (addiu a3,zero,0xc8); SF2 has none, so widen the stored X half by the revealed margin here, keeping the
 * game's own 0x3FF cap. Without this, polygons with every vertex in the new side area are not drawn. */
#define SF2_VERTEX_BOUND_PC   0x8001DBE8u
#define SF2_VERTEX_BOUND_WORD 0xAC6A03A0u   /* sw $t2, 0x3A0($v1) */
static void sf2_widen_vertex_bound(struct CPUState* cpu, uint32_t address) {
    (void)address;
    uint32_t t2 = cpu->gpr[10];
    uint32_t x = (t2 & 0xFFFFu) + (uint32_t)psx_mod_widescreen_x_margin();
    if (x > 0x3FFu) x = 0x3FFu;
    cpu->gpr[10] = (t2 & 0xFFFF0000u) | x;
    psx_mod_counter_add("sf2.widescreen.vertex_bound", 1);
}

/* Per-cell test: the renderer projects each cell's bounding corners and skips the cell when every corner in depth
 * range lies beyond |SX| > $a1 on the same side. $a1 comes from `mflo $a1` at 0x8001DC20 (H and the caller's size),
 * so it is widened right before the next instruction by the margin. Without this, wall cells whose corners all sit
 * in the new side area are not drawn (black wedges). SF3: 0x8001E254, same word. */
#define SF2_CELL_BOUND_PC   0x8001DC24u
#define SF2_CELL_BOUND_WORD 0x3C028012u   /* lui $v0, 0x8012 */
static void sf2_widen_a1(struct CPUState* cpu, uint32_t address) {
    cpu->gpr[5] += (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add(address == SF2_CELL_BOUND_PC ? "sf2.widescreen.cell_bound" : "sf2.widescreen.origin_test", 1);
}

/* Three copies of the object/section origin test (0x8001AA5C, 0x80018868, 0x80099EF0): RTPS the origin, keep it
 * while 0 < SZ <= $a0 and |SX| < $a1, where $a1 is the caller's half-width (200, 240, 205, 400, 140, 150...). Hook
 * the compare (sub $t2,$t2,$a1) so every caller, including computed ones, gets the revealed margin. $a1 is an
 * argument register, so the caller does not rely on it afterwards. Without this, objects and characters whose
 * origin sits in the new side area are not drawn. */
#define SF2_ORIGIN_TEST_WORD 0x01455022u   /* sub $t2, $t2, $a1 */
static const uint32_t sf2_origin_test_pcs[] = { 0x8001AAB4u, 0x800188C0u, 0x80099F48u };

/* Size test of a big polygon (0x8001F498, called from the world renderer at 0x8001EB48 and the subdividers):
 * t6 = min SX - 192 (bgtz at 0x8001F600) or max SX + 192 (bltz at 0x8001F608) takes a polygon entirely beyond the
 * 4:3 edge as off screen and leaves it whole. In the revealed margin that polygon is on screen, and left whole a
 * near wall piece there shows as a black wedge (SF3: Tokyo hotel). Move both bounds out by the margin, so it is
 * subdivided as it would be on the 4:3 screen. */
#define SF2_SIZE_RIGHT_PC   0x8001F600u
#define SF2_SIZE_RIGHT_WORD 0x1DC00009u   /* bgtz $t6, +9 */
#define SF2_SIZE_LEFT_PC    0x8001F608u
#define SF2_SIZE_LEFT_WORD  0x05C00007u   /* bltz $t6, +7 */
static void sf2_widen_size_right(struct CPUState* cpu, uint32_t address) {
    (void)address;
    cpu->gpr[14] -= (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add("sf2.widescreen.size_right", 1);
}
static void sf2_widen_size_left(struct CPUState* cpu, uint32_t address) {
    (void)address;
    cpu->gpr[14] += (uint32_t)psx_mod_widescreen_x_margin();
    psx_mod_counter_add("sf2.widescreen.size_left", 1);
}

/* The bars beside 4:3 screens (movies, menus, briefings) in the wide view: black as on the PS1, or a dimmed
 * mirror / edge stretch / repeat of the picture (psxrecomp abf530e4c; same option as SF3). Only the bars change.
 * SF2_SIDE_FILL ("black", "mirror", "stretch", "repeat") overrides the option for a test run. */
static void sf2_side_fill_activate(void) {
    static const struct { const char* name; int mode; } modes[] = {
        { "black", PSX_MOD_SIDE_FILL_BLACK }, { "mirror", PSX_MOD_SIDE_FILL_MIRROR },
        { "stretch", PSX_MOD_SIDE_FILL_STRETCH }, { "repeat", PSX_MOD_SIDE_FILL_REPEAT },
    };
    char choice[16];
    const char* fill = getenv("SF2_SIDE_FILL");
    if (!fill || !*fill) {
        if (!psx_mod_current_option_value("side_fill", choice, sizeof choice)) return;
        fill = choice;
    }
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++)
        if (strcmp(fill, modes[i].name) == 0) { (void)psx_mod_set_side_fill(modes[i].mode); return; }
}

/* The story movies are 2:1 pictures (160 of 240 lines), so the 4:3 screen they sit in leaves black bars on all four
 * sides of a wide view. "full" enlarges them to the view's width, uncropped; the 4:3 movies (logos) and the title
 * keep their size. Same option as SF3. SF2_MOVIE_FIT (full / original) overrides it for a test run. */
static void sf2_movie_fit_activate(void) {
    char choice[16];
    const char* fit = getenv("SF2_MOVIE_FIT");
    if (!fit || !*fit) {
        if (!psx_mod_current_option_value("movie_fit", choice, sizeof choice)) return;
        fit = choice;
    }
    if (strcmp(fit, "full") == 0) (void)psx_mod_set_movie_fit(PSX_MOD_MOVIE_FIT_FILL);
}

static void sf2_widescreen_activate(void) {
    const char* aspect = getenv("SF2_WIDESCREEN");
    unsigned num = 0, den = 0;
    int adaptive = 0;
    if (aspect && strcmp(aspect, "fit") == 0) {
        adaptive = 1;
        num = 16u;
        den = 9u;
    } else if (aspect && *aspect) {
        if (sscanf(aspect, "%u:%u", &num, &den) != 2) return;
    } else {
        char choice[16];
        if (!psx_mod_current_option_value("aspect", choice, sizeof choice)) return;
        adaptive = strcmp(choice, "fit") == 0;
        if (adaptive) {
            num = 16u;
            den = 9u;
        } else if (sscanf(choice, "%u_%u", &num, &den) != 2) {
            return;
        }
    }
    if (!num || !den) return;
    if ((uint64_t)num * 3u == (uint64_t)den * 4u) return;   /* 4:3 is the original view */
    /* Capped at 21:9, as in SF3 (9c322ce649): the bounds below follow the live margin, so the sides of a 21:9 view
     * are drawn like the 16:9 ones; wider was not checked. */
    if ((uint64_t)num * 9u > (uint64_t)den * 21u) { num = 21u; den = 9u; }
    if (!psx_mod_set_fixed_display_aspect(num, den)) return;
    /* Fit to window: starts at 16:9, follows the window from 4:3 up to 21:9. */
    if (adaptive) (void)psx_mod_set_adaptive_display_aspect(21u, 9u);
    /* In-engine cutscenes draw their letterbox as opaque black quads spanning the 4:3 width at the centred draw
     * offset (192,120); widen them over the revealed margins. */
    psx_mod_set_widescreen_band_extension(1);
    sf2_side_fill_activate();
    sf2_movie_fit_activate();
}

PSX_MOD_CONSTRUCTOR(sf2_register_widescreen) {
    (void)psx_mod_register_activation_plugin("sf2.widescreen", sf2_widescreen_activate);
    (void)psx_mod_register_instruction_plugin("sf2.widescreen", SF2_VERTEX_BOUND_PC, SF2_VERTEX_BOUND_WORD,
                                              sf2_widen_vertex_bound);
    (void)psx_mod_register_instruction_plugin("sf2.widescreen", SF2_CELL_BOUND_PC, SF2_CELL_BOUND_WORD,
                                              sf2_widen_a1);
    (void)psx_mod_register_instruction_plugin("sf2.widescreen", SF2_SIZE_RIGHT_PC, SF2_SIZE_RIGHT_WORD,
                                              sf2_widen_size_right);
    (void)psx_mod_register_instruction_plugin("sf2.widescreen", SF2_SIZE_LEFT_PC, SF2_SIZE_LEFT_WORD,
                                              sf2_widen_size_left);
    for (unsigned i = 0; i < sizeof sf2_origin_test_pcs / sizeof sf2_origin_test_pcs[0]; i++)
        (void)psx_mod_register_instruction_plugin("sf2.widescreen", sf2_origin_test_pcs[i], SF2_ORIGIN_TEST_WORD,
                                                  sf2_widen_a1);
}
