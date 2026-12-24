/* Syphon Filter 2: draw world walls and floors that pass behind the camera.
 *
 * Port of Syphon Filter 3's sf3_near_clip.c (same Eidetic engine). Every site was found in SF2 by instruction pattern
 * and function alignment (analysis/research/render/report.md, local) and is registered on its exact instruction word,
 * so another disc fails closed instead of patching the wrong code.
 *
 * What it fixes. The PS1 has no near clipping. A world vertex behind the camera (or nearer than H/2, where the GTE
 * divide overflows) gets a clamped SX/SY, so:
 *   - the world renderer drops a polygon whose vertices are all flagged off screen (|SX| > the per-call bound, either
 *     side): a floor or wall running past the camera, with corners behind it, vanishes and leaves a hole;
 *   - polygons that are kept reach the GPU with clamped corners: stretched wedges and strips beside the camera;
 *   - the facing test (NCLIP on the clamped corners) can throw a front face away, and big near polygons are cut into
 *     pieces from clamped screen midpoints that do not meet.
 * This mod keeps such polygons, decides their facing from the true 3D corners, keeps them whole, and makes sure every
 * corner's packet word carries its homogeneous projection, so the runtime near clip (psx_mod_set_near_clip) clips them
 * against the camera plane on the OpenGL renderer. Render-only: it changes only registers and packet data on the
 * world drawing path; with SF2_NEAR_CLIP=0 every hook returns before touching anything.
 *
 * World renderer FUN_8001DA48 (runs from the AOT image of its self-patched body, aot/overlays.json). It transforms
 * each cell's vertices once (RTPT at 0x8001E264, sources 8 bytes each at s2: VXY, VZ) into 12-byte records at v1:
 * +0 SXY (swc2, unpacked, GTE saturation -1024..1023), +4 SZ | 0x10000 when |SX| > [0x1F8003A0].lo (0x8001E294..),
 * +8 colour. Polygons index records by byte offset: t0/t1/t2 (and t9 for a quad, t8 < 0) at 0x8001E5D4..E5E0, so the
 * source of record ptr is s2 + (ptr - v1) / 12 * 8.
 *   0x8001E60C bltz t3 (05600077)   flag sum (sll 13): every vertex flagged -> polygon dropped. SF3 has a same-side
 *                                   test (8001EDA4 bnez t7) instead; SF2's older test also drops polygons whose
 *                                   corners lie off screen on both sides. polygon(): project the corners, clear t3
 *                                   when one is nearer than H/2. Every polygon passes here (SF3: 8001ED80).
 *   0x8001E6AC bltz t7 (05E002A8)   facing on NCLIP's MAC0 (mfc2 at 0x8001E6A4); back faces go to 0x8001F150 and are
 *                                   dropped unless double-sided. SF3 hooks `mtlo zero` (8001EDC8) between mfc2 and
 *                                   branch; SF2 has no such instruction (its delay slot is `lui t6`), so the branch
 *                                   itself is hooked, where the mfc2 result is committed in native and dirty-RAM code.
 *                                   The game's self-patch table (0x8001122C, applied by 0x8001125C) can rewrite it to
 *                                   bgez t7 (05E102A8); the hook then does not match and the stock test runs. The
 *                                   correction itself only fixes MAC0's sign to the 3D winding, so it is right for
 *                                   either variant; "bgez" counts polygons drawn while the variant is in place.
 *   0x8001E7D8 / 0x8001E958 / 0x8001E988 sw s3,0(t0) (AD130000)   triangle / quad links. SXY at s3+8/+0x14/+0x20
 *                                   (+0x2C, the quad's 4th, copied with lw/sw from its record). Unlike SF3 (packed
 *                                   11-bit words, no record survives) the GTE's own projection record reaches these
 *                                   words through swc2/lwc2/swc2 and the 4th's word copy; link() counts those
 *                                   ("native") and attaches its own projection only to words without one.
 *   0x8001EA98 nop                  quad halves after the link: a3 = MAC0(v0,v1,v2), t0 = MAC0(v2,v1,v3). Set both
 *                                   from the 3D corners for a near quad. Also records which corners stay.
 *   0x8001EB48 jal 0x8001F498 (0C007D26)  size test; a polygon that passes is queued (0x8001EC2C) and subdivided later
 *                                   (packet s3-0x34, or s3-0x28 for a triangle, as 0x8001EB84 computes it).
 *   0x8001EB50 beq v0,zero (10400003), 0x8001EB78 beq v0,zero (1040FF1D)  v0 != 0 queues the polygon for
 *                                   subdivision from clamped midpoints: keep a near polygon whole (v0 = 0).
 * Subdividers (boot EXE code): quad 0x8001F7C4 links 0x800202B4/0x80020360/0x8002040C/0x800204C0, triangle 0x80020E44
 * links 0x80021200/0x800212AC (sw s3,0(a1), ACB30000): source packet a0, new sub-quad s3, same layout as SF3. Place
 * each new corner by its texture coordinates on the source and attach the weighted mix of the source's records.
 * Object renderer (boot EXE, SF3's code at -0x448): 0x80018BA0 andi at,t7,0x20 (31E10020), after the three SXY swc2
 * to s3+8/+0x14/+0x20; V0..V2 still in GTE data 0-5. Shared with sf2.character-geometry (hooks are per plugin id).
 *
 * A corner counts as clamped when its SXY is saturated, when it is nearer than H/2, or when its view x/y lies outside
 * IR1/IR2's 16-bit range: RTPT clamps IR before the divide, so such a corner stops at |SX| = H * 0x7FFF / SZ (COLO:
 * 1020 instead of 1025 at SZ 1220; at SZ 4000 it stops at 311, inside the 16:9 margin). Only clamped polygons get
 * their facing changed; the others keep the game's own NCLIP.
 * Seen at run time (2026-12-10, analysis/nearclip, local): the GTE's records reach every world packet word (link:
 * thousands native, 0 attached); this mod's projection matches the game's SX/SY within 2 px for every unclamped
 * corner (GULAG/AIRBASE 0 misses, COLO 9 of 14,041 at the extreme edge). Keeping near polygons whole fixes the wall
 * pressed against the camera in AIRBASE (streaked from clamped corners otherwise); the subdivision records fix the
 * GULAG wall beside the camera (kinked tile lines). With the whole mod on, a black wedge at the 16:9 right edge in
 * LABS1 is filled (which part does it was not isolated).
 *
 * Links into Smooth Motion (sf2_scene.c, as SF3's sf3_near_clip.c does): size_test hands the queued source polygon
 * and its corners to sf2_scene_sub_source, and sf2_subdiv_corner_placed tells the scene which corners of a sub-quad
 * this mod placed at their projection (the in-betweens draw those there too). Both run only with near clip on.
 * Switches: SF2_NEAR_CLIP=0 off; SF2_SUBDIV_PLACE=0, SF2_SUBDIV_PARTIAL=0, SF2_SUBDIV_PLACE_MAX=<px> as in SF3;
 * SF2_SUBDIV_WHOLE=0 (mod_cmd "w0") splits polygons with no corner near the camera, as the game does;
 * SF2_SUBDIV_WHOLE_CLAMPED=0 (mod_cmd "c0") splits those with a corner clamped past the screen edge.
 * Debug server: mod_cmd sf2_near "" (state and counters), "0"/"1" (off/on), "z" (zero counters), "p0/p1", "r0/r1",
 * "m<px>", "b<N>" (test runs: pause the host at vblank N); A/B switches "k0", "f0", "n0", "q0" (below). */
/* The engine code is shared with the other Syphon Filter ports (port-common/sf-engine/sf_near_clip.c, MIT); this file
 * holds SF2's sites, registers and layouts, with the notes that name SF2 addresses.
 *   polygon    The polygon being drawn is set at 0x8001E60C: t3 = (sum of the corners' +4 words, a triangle adding
 *              0x10000) << 13; negative when every corner is flagged off screen. A corner just behind the camera can
 *              keep ordinary-looking SX/SY with SZ 0 (SF3 widescreen, Tokyo stairwell); a corner far to the side stops
 *              at |SX| = H * 0x7FFF / SZ (SZ 1220: 1020; SZ 4000: 311, inside the 16:9 margin); the divide overflow at
 *              z = H/2 ('<' left a one-frame black wedge in SF3's Tokyo hotel corridor).
 *   facing     0x8001E6AC bltz t7: t7 = NCLIP's MAC0 on the clamped corners.
 *   halves     0x8001EA98, a linked quad's halves: a3 = MAC0(v0, v1, v2) (0x8001EA88), t0 = MAC0(v2, v1, v3)
 *              (0x8001EA94). One half facing away drops a corner (0x8001EAAC / 0x8001EAE4), both empty the packet
 *              (0x8001E804).
 *   size_test  0x8001EB48 jal 0x8001F498: source a0 = s3-0x34, or s3-0x28 for a triangle. mfhi t7 at 0x8001EB44: s3
 *              after a triangle (0x8001E7E0), 0 after a quad (0x8001EA1C).
 *   no_split   0x8001EB50 / 0x8001EB78 (beq v0,zero). Kept whole when geometry correction is on: GULAG tile walls; SF1
 *              SUBWAY, ported from SF1 37aed5d. The cutters (quad 0x8001F7C4, triangle 0x80020E44) run no GTE
 *              command: their only cop2 use is MAC1/MAC2 as scratch and SXY loads for the recursive size test. A
 *              polygon with a clamped corner is kept whole too (whole_clamped): in SF3 that once made the Tokyo
 *              corridor painting flash dark, which SF1 has not shown. Split, a clamped polygon's pieces do not meet
 *              (SF1 SUBWAY: slabs of the wall beside the camera).
 *   object     Object renderer (0x800188E0): RTPT at 0x80018A60, SXY0-2 stored to s3+8/+0x14/+0x20, V0-V2 still in
 *              GTE data 0-5 at 0x80018BA0.
 *   subs       Subdivision (quad 0x8001F7C4 and triangle 0x80020E44, recursive): source packet a0, emptied by
 *              sb zero,3(a0) at 0x8001F838. Placing new corners where perspective puts them fixed SF3's wobbling Tokyo
 *              corridor painting; a source corner without a record gives none to the corners built from it (SF3:
 *              returning for the whole piece left a dark crack along a near helicopter rotor blade).
 *   scene      sf2_scene.c's hook at the same sub-quad store asks sf2_subdiv_corner_placed, whichever of the two
 *              plugins runs first. */
#include "cpu_state.h"
#include "mod_plugins.h"
#include "sf_near_clip.h"
#include <stdint.h>

void sf2_scene_sub_source(uint32_t packet, unsigned n, const uint8_t order[4]); /* sf2_scene.c */

static const sf_near_clip_config k_sf2_near_clip = {
    .id = "sf2.near-clip",
    .tag = "sf2",
    .package = "sf2.enhancement.near-clip 1.0",
    .command = "sf2_near",
    .env_near_clip = "SF2_NEAR_CLIP",
    .env_whole = "SF2_SUBDIV_WHOLE",
    .env_whole_clamped = "SF2_SUBDIV_WHOLE_CLAMPED",
    .env_place = "SF2_SUBDIV_PLACE",
    .env_partial = "SF2_SUBDIV_PARTIAL",
    .env_place_max = "SF2_SUBDIV_PLACE_MAX",
    .env_debug = "SF2_NEAR_DEBUG",
    .polygon = {0x8001E60Cu, 0x05600077u},   /* bltz t3 (flag-sum drop) */
    .facing = {0x8001E6ACu, 0x05E002A8u},    /* bltz t7 (NCLIP facing); self-patched to bgez t7 (05E102A8) */
    .links = {{0x8001E7D8u, 0xAD130000u}, {0x8001E958u, 0xAD130000u}, {0x8001E988u, 0xAD130000u}}, /* sw s3,0(t0) */
    .halves = {0x8001EA98u, 0x00000000u},    /* nop after 2nd NCLIP */
    .size_test = {0x8001EB48u, 0x0C007D26u}, /* jal 0x8001F498 */
    .no_split = {{0x8001EB50u, 0x10400003u}, {0x8001EB78u, 0x1040FF1Du}}, /* beq v0,zero */
    .object_tri = {0x80018BA0u, 0x31E10020u}, /* andi at,t7,0x20 */
    .subs = {{0x800202B4u, 0xACB30000u}, {0x80020360u, 0xACB30000u}, {0x8002040Cu, 0xACB30000u},
             {0x800204C0u, 0xACB30000u}, {0x80021200u, 0xACB30000u}, {0x800212ACu, 0xACB30000u}}, /* sw s3,0(a1) */
    .tri_subdivider = 0x80020E44u,
    .reg_records = 3,                /* v1 */
    .reg_sources = 18,               /* s2 */
    .reg_corner = {8, 9, 10, 25},    /* t0 t1 t2 t9 */
    .reg_quad = 24,                  /* t8 */
    .reg_flags = 11,                 /* t3 */
    .reg_mac0 = 15,                  /* t7 */
    .reg_packet = 19,                /* s3 */
    .reg_half = {7, 8},              /* a3 t0 */
    .reg_tri_after = 15,             /* t7 (mfhi) */
    .reg_split = 2,                  /* v0 */
    .reg_sub_src = 4,                /* a0 */
    .record_size = 12,               /* +0 SXY, +4 SZ | 0x10000 when |SX| > [0x1F8003A0].lo, +8 colour */
    .record_sz = 4,
    .source_size = 8,                /* VXY, VZ (lwc2 pairs at 0x8001E240..E254) */
    .source_xyz = {0, 2, 4},
    .packet_xy = {0x08, 0x14, 0x20, 0x2C},
    .packet_uv = {0x0C, 0x18, 0x24, 0x30},
    .packet_code = 4,
    .source_back = {0x28, 0x34},
    .sub_source = sf2_scene_sub_source,
};

/* sf2_scene.c, at the same sub-quad link (pc): was corner i of sub-quad s3 placed at its projection? It is drawn
 * there then, so the in-betweens take the corner's homogeneous mix too. */
int sf2_subdiv_corner_placed(struct CPUState* cpu, uint32_t pc, int i) {
    return sf_near_clip_corner_placed(cpu, pc, i);
}

PSX_MOD_CONSTRUCTOR(sf2_register_near_clip) {
    sf_near_clip_register(&k_sf2_near_clip);
}
