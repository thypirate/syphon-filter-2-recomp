/* Syphon Filter 2: distant characters keep their full model.
 *
 * Port of Syphon Filter 3's sf3_draw_distance.c (full-model part only; same Eidetic engine). Each character type has
 * its full model at type+0x20 and may have a simpler one at type+0x24. The character draw loop (0x80019854) stores
 * the full model in its frame (lw s3,0x20(a3) at 0x80019CD4, sw s3,0xA8($sp) at 0x80019CE4), then, per draw, swaps in
 * the simpler one (0x8001A23C..0x8001A278) when the type has one, the character's depth value (halfword 0x110($sp))
 * is 0x400 or more and the byte 0x90($sp) is set: (FUN_8004AB8C() & 0xFF) == 0, stored at 0x800199AC (SF3's
 * aiming-mode test FUN_8004c0ac, same place in the loop). The hook on that swap's store, sw $v1,0xA8($sp) at
 * 0x8001A278, puts the full model back in $v1 ($v1 is not read again before 0x8001A2A8 / 0x8001A374 overwrite it), so
 * the full model is drawn at any distance. Found by the far_model_select signature (syphon-filter-engine skill); the
 * loop matches SF3's FUN_80019c18 instruction for instruction around the site, including the 0x200..0x400 fades that
 * also read type+0x24 (0x80019EFC, 0x8001A128), which SF3 leaves alone too.
 *
 * The simpler model is kept when the frame's primitive buffer is nearly full: the game writes primitives from the
 * work pointer [0x8013E6DC] into one of two buffers ([0x8011F4A0] / [0x8011F4A4], indexed by the halfword gp+0x28;
 * size gp+0x6C; gp = 0x8011EC64, set at 0x800F8614) and does not check the room while drawing characters. The game's
 * own check (0x800148DC..0x8001491C: base + size - pointer < 0x1451) is the same as SF3's at 0x80014A84. The world,
 * object and subdivision renderers stop at a limit, gp+0x68 = base + size - 0x1000 (or - 0x400; 0x800130C0 /
 * 0x800130D0; read at 0x8001DAD4, 0x80018910, 0x8001F81C, 0x80020E9C), so in SF2 a frame made heavier by full models
 * loses scenery polygons before it overflows. Characters come first in a frame (at the hook at least 89% of the
 * buffer was free in every test run, 10 levels), so the guard looks at the whole previous frame (track_frame_use):
 * within 8 KB of the end, distant characters keep the simpler model for at least a second, and they get the full
 * model back only when the frame has room for it again: the guard measures what each character draw adds to the
 * buffer (draw_begin / draw_end) and so knows how much bigger the frame would be with the full models (s_extra).
 *
 * Launcher: Mods > Distant Characters > Distant characters: full model (on). SF2_FULL_MODELS=0/1 overrides it for a
 * test run; debug: mod_cmd sf2_dc [reset | full0 | full1 | margin <bytes>]. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mod_plugins.h"
#include "cpu_state.h"

static int s_full_models = 1;
static uint32_t s_full_kept, s_low_for_room, s_far_draws, s_far_differ; /* debug counters */
static uint32_t s_min_room = 0xFFFFFFFFu; /* least room seen at the hook since the last "reset" (debug) */

#define FAR_MODEL_STORE 0x8001A278u /* sw $v1,0xA8($sp): $v1 = the simpler model */
#define FAR_MODEL_WORD 0xAFA300A8u
#define WORK_PTR 0x8013E6DCu   /* next free byte of the frame's primitive buffer */
#define WORK_BASES 0x8011F4A0u /* the two buffers' bases, indexed by the frame's buffer index [gp+0x28] */
#define WORK_INDEX 0x8011EC8Cu /* gp+0x28 (halfword) */
#define WORK_SIZE 0x8011ECD0u  /* gp+0x6C: buffer size, set per level */
#define FULL_MODEL_ROOM 0x8000u /* keep the simpler model unless this much of the buffer is still free */
/* ... and while the last frame left less than this free at its end (debug: mod_cmd sf2_dc margin <bytes>). SF3's
 * value. Measured 2026-12-12 (21 savestates incl. GARAGE, standing and running, 16:9): SF2 runs closer to the end
 * than SF3. The COLO opening scene (parachutists) uses 89.7% without full models (95,476 of 106,440 bytes); with
 * full models its busiest frame is 100,520 at 16 KB, 100,792 at 8 KB and 103,596 with no margin, which is past the
 * scenery limit (size - 0x1000 = 102,344). Every other level stays at or below 80%, LABS2 87% with or without full
 * models. At 16 KB the simpler models stay for about a fifth of the COLO opening's vblanks.
 * 2026-12-15, 8 KB: at 16 KB the guard also tripped where nothing was at risk and made the models flip. GULAG, Lian
 * hanging from the catwalk (player save, two guards at depth >= 0x400): 79.3 KB with the simpler models, 88.3-89.5 KB
 * with the full ones, so 16 KB from the end (88,904 of 105,288) was crossed every few seconds and the guards switched
 * between the two models every 1-3 s; the scenery limit (101,192) was 11.7 KB away. 8 KB still leaves 4 KB above
 * the scenery limit for a frame that grows suddenly.
 * 2026-12-22, 6 KB tried and kept at 8 KB: 6 KB (trips at 100,296, 2 KB before the scenery limit) stopped the trips at
 * the COLO wreck (same savestate (-2302, 10036), two turns, busiest frame 98,572: 8 KB 2 trips, 6 KB none), but a
 * frame growing faster than 2 KB from below the margin then reached the scenery limit: the COLO opening's camera cut
 * (34,820, 99,216, then 105,064) and a turn at the wreck (-2645, 9982) (92,900, 99,920, then 105,392). At 8 KB both
 * trip one frame earlier (99,216 and 99,920 are past 98,248) and, with the early check in track_frame_use, no frame
 * reached the limit in these runs (busiest 99,216 and 99,900). Counting the frame's growth as well kept 6 KB below
 * the limit too but tripped more often than 8 KB (5 and 4 trips against 2 and 1). */
static uint32_t s_margin = 0x2000u;
#define FULL_MODEL_HOLD 60u /* vblanks the simpler models stay at least once the margin was crossed */
/* Bytes left in this frame's primitive buffer (base + size - work pointer, as the game computes it at 0x800148DC for
 * its own 0x1451-byte check), or 0 when the pointer is outside it. */
static uint32_t work_room(void) {
    const uint32_t idx = psx_mod_read_word(WORK_INDEX) & 1u, ptr = psx_mod_read_word(WORK_PTR),
                   base = psx_mod_read_word(WORK_BASES + 4u * idx), size = psx_mod_read_word(WORK_SIZE);
    if (!base || !size || size > 0x100000u || ptr < base || ptr >= base + size) return 0;
    return base + size - ptr;
}
/* Characters are drawn first in a frame (scenery and objects follow), so the room left when one is drawn says little
 * about the frame's end. Each vblank therefore samples the work pointer: a frame's packets stay in place while the
 * game waits for its vsync, so the largest use seen in one buffer before the game moves to the other is that frame's
 * total. */
static uint32_t s_fill_buf = 2, s_fill_max, s_last_use, s_peak_use, s_hold;
/* The simpler models are in use because a frame came near the end (s_simple). Going back to the full models while
 * the scene stays as heavy only makes the next frames cross the margin again: the 16 KB guard with a plain one-second
 * hold switched the GULAG guards between the two models every 1-3 s. So the guard needs what the full models would
 * add to the frame. Until 2026-12-22 it took the frame that crossed minus the second frame after it, which a camera
 * cut, a pause or a turn between the two inflates (the scene changes, not only the models), so the simpler models
 * could stay long after the frame had room again. Now each character draw is measured: the draw loop (0x80019C8C ..
 * 0x8001A650, one pass per character, called once per frame from 0x800132BC with its entry at 0x8001984C) writes the
 * character's primitives at the work pointer, so the pointer's growth across one pass is what that draw cost. A far
 * draw with the full model records its cost per character type and full model (s_full_cost, the largest seen since
 * the last savestate load); a far draw with the simpler model adds the full cost minus its own to the frame's s_extra
 * (per buffer, as the frame is drawn). COLO, one character type (the wreck and the opening): a far
 * draw takes 1.5-2.3 KB with the simpler model and 4.4-5.4 KB with the full one. The COLO opening's parachutists
 * add 12.6-13.2 KB, where the old difference said 4.9 KB. Pausing right after a trip made the old cost 86,004 (the
 * trip frame minus the pause screen), so the simpler models stayed for all 342 frames after the game went on (84.4-86.7
 * KB frames, room for the full models); measured, they came back when the hold ended.
 * The full models come back once the hold is over and the last frame plus its s_extra stays 4 KB outside the margin
 * (a frame's use wanders by 1.5-3 KB while the camera stands still: GULAG catwalk 79.3-80.8 KB with the simpler
 * models, 86.9-89.8 KB with the full ones; with the cost alone the 16 KB test margin still switched 5 times in 600
 * frames there, with the 4 KB band once). */
static uint32_t s_simple;
#define FULL_MODEL_BACK 0x1000u
#define DRAW_LOOP_ENTRY 0x8001984Cu /* lui $v1,0x8012: the character draw function, once per frame */
#define DRAW_LOOP_ENTRY_WORD 0x3C038012u
#define DRAW_BEGIN 0x80019C8Cu /* lw $s3,0xE0($sp): first instruction of each character's pass */
#define DRAW_BEGIN_WORD 0x8FB300E0u
#define DRAW_END 0x8001A650u /* addiu $fp,$fp,1: every pass ends here (0x80019E60, 0x8001A3B8, 0x8001A3D4 jump here) */
#define DRAW_END_WORD 0x27DE0001u
#define COST_TYPES 16u
static struct { uint32_t type, model, bytes; } s_full_cost[COST_TYPES]; /* largest far full-model draw per type */
static uint32_t s_extra[2], s_extra_buf = 2, s_last_extra; /* per buffer: bytes the full models would add */
static uint32_t s_draw_ptr, s_draw_far, s_draw_type, s_draw_model, s_draw_simple; /* the pass being drawn */
static uint32_t s_est_draws, s_guess_draws; /* debug: simpler draws with a known full cost / with the fallback */
static uint32_t work_buffer(uint32_t ptr) { /* index of the buffer holding ptr, 2 = neither */
    const uint32_t size = psx_mod_read_word(WORK_SIZE);
    if (!size || size > 0x100000u) return 2;
    for (uint32_t i = 0; i < 2; i++) {
        const uint32_t base = psx_mod_read_word(WORK_BASES + 4u * i);
        if (base && ptr >= base && ptr < base + size) return i;
    }
    return 2;
}
static uint32_t s_entry_ptr;
static void draw_loop_entry(struct CPUState* cpu, uint32_t a) { /* a new frame's characters: start its s_extra */
    (void)cpu;
    (void)a;
    const uint32_t ptr = psx_mod_read_word(WORK_PTR), buf = work_buffer(ptr);
    if (buf != 2 && (buf != s_extra_buf || ptr < s_entry_ptr)) s_extra[buf] = 0; /* else a second call, same frame */
    s_extra_buf = buf;
    s_entry_ptr = ptr;
}
static void draw_begin(struct CPUState* cpu, uint32_t a) {
    (void)cpu;
    (void)a;
    s_draw_ptr = psx_mod_read_word(WORK_PTR);
    s_draw_far = 0;
}
static uint32_t* full_cost_slot(uint32_t type, uint32_t model, int add) {
    for (uint32_t i = 0; i < COST_TYPES; i++)
        if (s_full_cost[i].type == type && s_full_cost[i].model == model) return &s_full_cost[i].bytes;
    if (!add) return NULL;
    for (uint32_t i = 0; i < COST_TYPES; i++)
        if (!s_full_cost[i].type) {
            s_full_cost[i].type = type;
            s_full_cost[i].model = model;
            s_full_cost[i].bytes = 0;
            return &s_full_cost[i].bytes;
        }
    return NULL; /* more types than slots: their simpler draws use the fallback below */
}
static void draw_end(struct CPUState* cpu, uint32_t a) {
    (void)cpu;
    (void)a;
    if (!s_draw_far) return;
    s_draw_far = 0;
    const uint32_t ptr = psx_mod_read_word(WORK_PTR), buf = work_buffer(ptr);
    /* Drawn into this frame's buffer only (the game can point the work pointer elsewhere during a pass and puts it
     * back at 0x8001A57C; a pass that draws nothing, e.g. off screen, costs nothing with either model). */
    if (buf == 2 || buf != work_buffer(s_draw_ptr) || ptr <= s_draw_ptr) return;
    const uint32_t bytes = ptr - s_draw_ptr;
    if (!s_draw_simple) {
        uint32_t* c = full_cost_slot(s_draw_type, s_draw_model, 1);
        if (c && bytes > *c) *c = bytes;
        return;
    }
    if (buf != s_extra_buf) return;
    const uint32_t* c = full_cost_slot(s_draw_type, s_draw_model, 0);
    if (c && *c) {
        if (*c > bytes) s_extra[buf] += *c - bytes;
        s_est_draws++;
    } else { /* no full draw of this type seen yet: full models measured 2.1-3.4 times the simpler ones (COLO) */
        s_extra[buf] += bytes * 5u / 2u;
        s_guess_draws++;
    }
}
/* Debug statistics since the last "reset": frames seen, the largest growth of a frame's total over the one before,
 * frames within the margin of the end and frames within 5 KB of it (the world, object and subdivision renderers stop
 * at the limit gp+0x68 = buffer end - 0x1000 or - 0x400, set at 0x800130C0 / 0x800130D0; characters do not check). */
static uint32_t s_frames, s_max_grow, s_over_margin, s_near_limit, s_hold_vbl, s_switches;
static void track_frame_use(void) {
    const uint32_t ptr = psx_mod_read_word(WORK_PTR), size = psx_mod_read_word(WORK_SIZE);
    if (!size || size > 0x100000u) return;
    uint32_t buf = 2, use = 0;
    for (uint32_t i = 0; i < 2; i++) {
        const uint32_t base = psx_mod_read_word(WORK_BASES + 4u * i);
        if (base && ptr >= base && ptr < base + size) { buf = i; use = ptr - base; }
    }
    if (buf == 2) return;
    if (buf != s_fill_buf || use < s_fill_max) { /* the game started a new frame: the previous fill is complete */
        if (s_fill_buf != 2) {
            if (s_last_use && s_fill_max > s_last_use && s_fill_max - s_last_use > s_max_grow)
                s_max_grow = s_fill_max - s_last_use;
            s_last_use = s_fill_max;
            if (s_last_use > s_peak_use) s_peak_use = s_last_use;
            s_frames++;
            if (s_last_use + s_margin > size) s_over_margin++;
            if (s_last_use + 0x1400u > size) s_near_limit++;
            s_last_extra = s_extra[s_fill_buf];
        }
        s_fill_buf = buf;
        s_fill_max = use;
    } else s_fill_max = use;
    /* The frame being filled counts as soon as it crosses: the game builds a frame in one go and then waits out its
     * hold, so its total is known two vblanks before the next frame's characters are drawn. Waiting for the buffer
     * change instead left the next frame on the full models (COLO wreck turn, 8 KB: 99,920 crossed, the next frame
     * still used 102,960, over the scenery limit). */
    if ((s_fill_max > s_last_use ? s_fill_max : s_last_use) + s_margin > size) {
        if (!s_simple) { s_simple = 1; s_switches++; }
        s_hold = FULL_MODEL_HOLD;
    } else if (s_hold) s_hold--;
    else if (s_simple && s_last_use + s_last_extra + s_margin + FULL_MODEL_BACK <= size) {
        s_simple = 0;
        s_switches++;
    }
    if (s_simple) s_hold_vbl++;
}
/* A loaded savestate starts a new history: the frames before it say nothing about the ones after. */
static void forget_frame_use(void) {
    s_fill_buf = s_extra_buf = 2;
    s_fill_max = s_last_use = s_hold = s_simple = s_last_extra = s_extra[0] = s_extra[1] = s_draw_far = 0;
    memset(s_full_cost, 0, sizeof s_full_cost); /* the level may have other character types at the same addresses */
}
static void full_model(struct CPUState* cpu, uint32_t a) { /* sw $v1,0xA8($sp): $v1 = the simpler model */
    (void)a;
    const uint32_t room = work_room(), full = psx_mod_read_word(cpu->gpr[29] + 0xA8u);
    if (room < s_min_room) s_min_room = room;
    s_far_draws++;
    s_draw_far = cpu->gpr[3] != full; /* measure this pass (draw_end) when the two models differ */
    s_draw_type = cpu->gpr[7];        /* $a3: the character type, its models at +0x20 / +0x24 */
    s_draw_model = full;
    s_draw_simple = 1;
    if (cpu->gpr[3] != full) s_far_differ++;
    if (!s_full_models) return;
    if (room < FULL_MODEL_ROOM || s_simple) { s_low_for_room++; return; }
    cpu->gpr[3] = full; /* the full model, stored at 0x80019CE4 */
    s_draw_simple = 0;
    s_full_kept++;
}

static void apply(void) {
    char v[32];
    s_full_models = !psx_mod_current_option_value("full_models", v, sizeof v) || strcmp(v, "false") != 0;
    const char* e = getenv("SF2_FULL_MODELS");
    if (e && *e) s_full_models = *e != '0';
}

static void activate(void) {
    apply();
    fprintf(stdout, "sf2: distant characters %s\n", s_full_models ? "full model" : "simpler model (original)");
    fflush(stdout);
}

static int option_changed(const char* option_id, const char* value) {
    (void)option_id;
    (void)value;
    apply();
    return 1;
}

static int command(const char* args, char* reply, int cap) {
    if (args && !strcmp(args, "reset")) { /* restart the character counters, e.g. after a savestate load */
        s_full_kept = s_low_for_room = s_peak_use = s_far_draws = s_far_differ = 0;
        s_frames = s_max_grow = s_over_margin = s_near_limit = s_hold_vbl = s_switches = 0;
        s_est_draws = s_guess_draws = 0;
        s_min_room = 0xFFFFFFFFu;
    } else if (args && !strncmp(args, "full", 4)) /* "full0" / "full1": distant characters' model, for A/B runs */
        s_full_models = args[4] == '1';
    else if (args && !strncmp(args, "margin ", 7)) /* test the fallback: a larger margin trips it sooner */
        s_margin = (uint32_t)strtoul(args + 7, NULL, 0);
    /* min_room: least room left in the primitive buffer when a distant character was about to be drawn (-1 = none
     * since the reset); last_use / peak_use: bytes the last frame / the busiest frame since the reset used; hold:
     * vblanks the simpler models stay because a frame came within the margin of the end; far_draws / far_differ:
     * draws that reached the swap / of them, the ones whose simpler model is not the full one; frames, max_grow,
     * over_margin, near_limit: the frame statistics above; hold_vbl: vblanks with the simpler models in use for room;
     * simple / cost / switches: the room fallback is on / what the full models would add to the last frame (s_extra) /
     * how often it came on or went off; full_cost: the largest full-model draw measured for any character type;
     * est_draws / guess_draws: simpler draws whose full cost was measured / estimated. Measured whether or not full
     * models are on. */
    uint32_t full_cost = 0;
    for (uint32_t i = 0; i < COST_TYPES; i++)
        if (s_full_cost[i].bytes > full_cost) full_cost = s_full_cost[i].bytes;
    return snprintf(reply, (size_t)cap,
                    "{\"full_models\":%d,\"far_draws\":%u,\"far_differ\":%u,\"full_kept\":%u,\"low_for_room\":%u,"
                    "\"min_room\":%d,\"room\":%u,\"size\":%u,\"last_use\":%u,\"peak_use\":%u,\"hold\":%u,\"margin\":%u,"
                    "\"frames\":%u,\"max_grow\":%u,\"over_margin\":%u,\"near_limit\":%u,\"hold_vbl\":%u,"
                    "\"simple\":%u,\"cost\":%u,\"switches\":%u,\"full_cost\":%u,\"est_draws\":%u,\"guess_draws\":%u}",
                    s_full_models, s_far_draws, s_far_differ, s_full_kept, s_low_for_room,
                    s_min_room == 0xFFFFFFFFu ? -1 : (int)s_min_room, work_room(), psx_mod_read_word(WORK_SIZE),
                    s_last_use, s_peak_use, s_hold, s_margin,
                    s_frames, s_max_grow, s_over_margin, s_near_limit, s_hold_vbl, s_simple, s_last_extra, s_switches,
                    full_cost, s_est_draws, s_guess_draws);
}

#define ID "sf2.distant-characters"
PSX_MOD_CONSTRUCTOR(sf2_register_distant_characters) {
    (void)psx_mod_register_command("sf2_dc", command);
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_option_changed_plugin(ID, option_changed);
    (void)psx_mod_register_vblank_plugin(ID, track_frame_use);
    (void)psx_mod_register_savestate_plugin(ID, forget_frame_use);
    (void)psx_mod_register_instruction_plugin(ID, FAR_MODEL_STORE, FAR_MODEL_WORD, full_model);
    (void)psx_mod_register_instruction_plugin(ID, DRAW_LOOP_ENTRY, DRAW_LOOP_ENTRY_WORD, draw_loop_entry);
    (void)psx_mod_register_instruction_plugin(ID, DRAW_BEGIN, DRAW_BEGIN_WORD, draw_begin);
    (void)psx_mod_register_instruction_plugin(ID, DRAW_END, DRAW_END_WORD, draw_end);
}
