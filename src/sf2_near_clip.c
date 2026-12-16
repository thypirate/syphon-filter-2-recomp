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
#include "cpu_state.h"
#include "mod_plugins.h"
#include "pgxp.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID "sf2.near-clip"
extern int gte_geometry_correction_enabled(void);
void sf2_scene_sub_source(uint32_t packet, unsigned n, const uint8_t order[4]); /* sf2_scene.c */

static int enabled;
/* A/B switches for test runs (mod_cmd sf2_near k0/f0/n0, or SF2_NEAR_DEBUG="k0 f0"): keep near polygons the flag-sum
 * test drops, fix facing and quad halves, keep near polygons whole. All on by default. */
static int keep_on = 1, face_on = 1, whole_on = 1, subrec_on = 1; /* q0: no records on subdivided pieces */
static int whole_all = 1; /* w0: split polygons with no corner near the camera, as the game does */
/* c0: split a polygon with a corner clamped far past the screen edge (in front of the camera), as the game does.
 * Split, its pieces come from the clamped corner and do not meet (SF1 SUBWAY: slabs of the wall beside the camera). */
static int whole_clamped = 1;
static uint32_t unsplit_all, unsplit_clamped;
/* Counters (mod_cmd sf2_near). fire[] counts every call of each hook, enabled or not. */
enum { F_POLY, F_FACING, F_LINK, F_HALVES, F_SIZE, F_NOSPLIT, F_SUBQ, F_SUBT, F_OBJ, F_COUNT };
static uint32_t fire[F_COUNT];
static uint32_t near_polys, kept, kept_linked, behind, dropped_far, bgez, refaced, halved, unsplit;
static uint32_t link_native, attached, queued_native, queued_attached, obj_native, attached_obj, checked, mismatched;

typedef struct {
    double x, y, z; /* homogeneous screen (x*z, y*z) and view depth */
    int ir;         /* view x or y outside IR1/IR2's -0x8000..0x7FFF: the GTE clamped it, so SX/SY stop short */
} Proj;
static uint32_t mm_x, ir_clamped; /* mismatches in x; corners whose IR1/IR2 the GTE clamped */
static double mm_last[6]; /* last mismatch: my sx, game sx, my sy, game sy, my z, game SZ */
static uint32_t last_h; /* GTE H at the last polygon */
static double kx = 1; /* horizontal scale vs H (widescreen squash), calibrated on visible corners */

static int16_t lo16(uint32_t w) { return (int16_t)(w & 0xFFFFu); }
static int16_t hi16(uint32_t w) { return (int16_t)(w >> 16); }
/* A GTE SXY word (x low half, y high half), saturated to -0x400..0x3FF by the GTE. */
static int saturated(uint32_t w) {
    const int32_t x = lo16(w), y = hi16(w);
    return x <= -1023 || x >= 1023 || y <= -1023 || y >= 1023;
}

/* View-space transform exactly as RTPS: MAC = (TR<<12 + R*V) >> 12. */
static Proj project_v(const struct CPUState* cpu, int32_t x, int32_t y, int32_t z) {
    const uint32_t* c = cpu->gte_ctrl;
    const int64_t r11 = lo16(c[0]), r12 = hi16(c[0]), r13 = lo16(c[1]), r21 = hi16(c[1]), r22 = lo16(c[2]),
                  r23 = hi16(c[2]), r31 = lo16(c[3]), r32 = hi16(c[3]), r33 = lo16(c[4]);
    const double vx = (double)((((int64_t)(int32_t)c[5] << 12) + r11 * x + r12 * y + r13 * z) >> 12);
    const double vy = (double)((((int64_t)(int32_t)c[6] << 12) + r21 * x + r22 * y + r23 * z) >> 12);
    const double vz = (double)((((int64_t)(int32_t)c[7] << 12) + r31 * x + r32 * y + r33 * z) >> 12);
    const double ofx = (int32_t)c[24] / 65536.0, ofy = (int32_t)c[25] / 65536.0, h = (uint16_t)c[26];
    return (Proj){ofx * vz + h * kx * vx, ofy * vz + h * vy, vz, vx > 32767 || vx < -32768 || vy > 32767 || vy < -32768};
}
/* A world vertex source: VXY at +0, VZ at +4 (lwc2 pairs at 0x8001E240..E254). */
static Proj project(const struct CPUState* cpu, uint32_t vaddr) {
    return project_v(cpu, (int16_t)psx_mod_read_half(vaddr), (int16_t)psx_mod_read_half(vaddr + 2),
                     (int16_t)psx_mod_read_half(vaddr + 4));
}

/* The polygon being drawn, set at 0x8001E60C. */
static uint32_t poly_v1, poly_s2, poly_ptr[4], poly_n;
static Proj proj[4];
static int poly_proj;  /* proj[] holds this polygon's corners */
static int poly_near;  /* 1: a corner is saturated or has a small SZ; 2: a corner is nearer than H/2 */
static int poly_clamped; /* the game's SXY of a corner is clamped: saturated, or nearer than H/2 */
static uint8_t poly_order[4], poly_slots; /* which corner sits in each packet slot after the quad-half test */
static int poly_valid;
static int poly_kept; /* this polygon was kept at 0x8001E60C */

static uint32_t src_of(uint32_t ptr) { return poly_s2 + (ptr - poly_v1) / 12u * 8u; }
static void compute_proj(const struct CPUState* cpu) {
    for (unsigned i = 0; i < poly_n; i++)
        proj[i] = project(cpu, src_of(poly_ptr[i]));
    poly_proj = 1;
}

/* 0x8001E60C bltz t3: t3 = (sum of the corners' +4 words, a triangle adding 0x10000) << 13; negative when every
 * corner is flagged off screen. Keep a polygon with a corner nearer than H/2; the runtime clips it. */
static void polygon(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_POLY]++;
    poly_valid = 0;
    poly_proj = 0;
    poly_near = 0;
    poly_clamped = 0;
    poly_kept = 0;
    if (!enabled)
        return;
    const uint32_t v1 = cpu->gpr[3];
    poly_v1 = v1;
    poly_s2 = cpu->gpr[18];
    poly_ptr[0] = cpu->gpr[8], poly_ptr[1] = cpu->gpr[9], poly_ptr[2] = cpu->gpr[10], poly_ptr[3] = cpu->gpr[25];
    poly_n = (int32_t)cpu->gpr[24] < 0 ? 4 : 3;
    for (unsigned i = 0; i < poly_n; i++)
        if (poly_ptr[i] < v1 || (poly_ptr[i] - v1) % 12u)
            return; /* not a record of this cell: leave the polygon alone */
    poly_valid = 1;
    poly_slots = (uint8_t)poly_n;
    for (unsigned i = 0; i < 4; i++)
        poly_order[i] = (uint8_t)i;
    const double h = (uint16_t)cpu->gte_ctrl[26];
    last_h = (uint16_t)cpu->gte_ctrl[26];
    for (unsigned i = 0; i < poly_n; i++) {
        const uint32_t sxy = psx_mod_read_word(poly_ptr[i]), sz = psx_mod_read_word(poly_ptr[i] + 4) & 0xFFFFu;
        /* Saturated, or an SZ near the camera: a corner just behind it can keep ordinary-looking SX/SY with SZ 0
         * (SF3 widescreen, Tokyo stairwell). */
        const int32_t sx = lo16(sxy), sy = hi16(sxy);
        if (saturated(sxy))
            poly_near = poly_clamped = 1;
        else if (sz <= h)
            poly_near = 1;
        /* RTPT saturates IR1/IR2 at 0x7FFF: a corner far to the side stops at |SX| = H * 0x7FFF / SZ (SZ 1220: 1020;
         * SZ 4000: 311, inside the 16:9 margin). Its SX/SY then sit near that limit; project it to know. */
        else if ((double)(sx < 0 ? -sx : sx) * sz >= h * 32000.0 || (double)(sy < 0 ? -sy : sy) * sz >= h * 32000.0)
            poly_near = 1;
    }
    if (psx_mod_read_word(0x8001E6ACu) != 0x05E002A8u)
        bgez++;
    if (!poly_near)
        return;
    compute_proj(cpu);
    /* The GTE's divide overflows when H >= 2 * SZ: a corner at exactly z = H/2 is clamped like one behind it (SF3:
     * '<' left a one-frame black wedge in the Tokyo hotel corridor). */
    for (unsigned i = 0; i < poly_n; i++)
        if (proj[i].z <= h / 2)
            poly_near = 2, poly_clamped = 1;
        else if (proj[i].ir)
            poly_clamped = 1, ir_clamped++;
    if (poly_near == 2)
        near_polys++;
    if ((int32_t)cpu->gpr[11] < 0) {
        double zmax = proj[0].z;
        for (unsigned i = 1; i < poly_n; i++)
            if (proj[i].z > zmax)
                zmax = proj[i].z;
        if (poly_near == 2 && zmax >= 1) {
            if (keep_on)
                cpu->gpr[11] = 0, poly_kept = 1;
            kept++; /* counted with keep_on off too: the polygons the A/B switch leaves dropped */
        } else if (poly_near == 2)
            behind++; /* every corner behind the GPU's clip plane (z = 1): nothing to draw, left dropped */
        else
            dropped_far++; /* all flagged, every corner in front: the game's own drop, left as is */
    }
}

/* Winding of three homogeneous corners: z0 z1 z2 times NCLIP's MAC0 while every corner is in front, and the sign of
 * the 3D winding otherwise. */
static double det3(const Proj* a, const Proj* b, const Proj* c) {
    return a->x * (b->y * c->z - b->z * c->y) - a->y * (b->x * c->z - b->z * c->x) + a->z * (b->x * c->y - b->y * c->x);
}
/* 0x8001E6AC bltz t7: t7 = NCLIP's MAC0 on the clamped corners; a front face whose clamped corner flipped the winding
 * was sent to the back-face path and dropped. */
static void facing(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_FACING]++;
    if (!enabled || !face_on || !poly_valid || !poly_clamped || !poly_proj)
        return;
    const double d = det3(&proj[0], &proj[1], &proj[2]);
    const int32_t mac0 = (int32_t)cpu->gpr[15];
    if (d > 0 && mac0 < 0)
        cpu->gpr[15] = 1, refaced++;
    else if (d < 0 && mac0 >= 0)
        cpu->gpr[15] = (uint32_t)-1, refaced++;
}

static const uint32_t k_xy[4] = {8, 0x14, 0x20, 0x2C};
/* Give packet slot `slot` (corner c) a projection record unless the GTE's own record reached the word. */
static int ensure_record(struct CPUState* cpu, uint32_t addr, unsigned c, uint32_t* native, uint32_t* added) {
    const uint32_t w = psx_mod_read_word(addr);
    PGXPProjection have;
    if (pgxp_load_projection(addr, w, &have)) {
        (*native)++;
        return 1;
    }
    if (!poly_proj)
        compute_proj(cpu);
    const double h = (uint16_t)cpu->gte_ctrl[26];
    const int ok = psx_mod_pgxp_attach_projection(addr, w, (float)proj[c].x, (float)proj[c].y, (float)proj[c].z,
                                                  (float)(h / 2));
    *added += (uint32_t)ok;
    return ok;
}

/* Packet links: check the projection against the game's own SX (calibrating the widescreen scale) and make sure every
 * corner of a near or clamped polygon carries a record. */
static void link(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_LINK]++;
    if (!enabled || !poly_valid || !poly_near)
        return;
    kept_linked += (uint32_t)poly_kept;
    const uint32_t s3 = cpu->gpr[19];
    const double h = (uint16_t)cpu->gte_ctrl[26], ofx = (int32_t)cpu->gte_ctrl[24] / 65536.0;
    for (unsigned i = 0; i < poly_n; i++) {
        const uint32_t w = psx_mod_read_word(s3 + k_xy[i]);
        const Proj* p = &proj[i];
        if (!saturated(w) && p->z >= h && !p->ir) { /* unclamped corner: check and calibrate */
            const double sx = p->x / p->z, game = lo16(w);
            checked++;
            if (fabs(sx - game) > 2 || fabs(p->y / p->z - hi16(w)) > 2) {
                mismatched++;
                mm_x += fabs(sx - game) > 2;
                mm_last[0] = sx, mm_last[1] = game, mm_last[2] = p->y / p->z, mm_last[3] = hi16(w), mm_last[4] = p->z;
                mm_last[5] = psx_mod_read_word(poly_ptr[i] + 4) & 0xFFFF;
            }
            const double vxh = (p->x - ofx * p->z) / kx; /* h * vx */
            if (fabs(vxh) > p->z * 64)
                kx += 0.02 * (((game - ofx) * p->z / vxh) - kx);
        }
    }
    for (unsigned i = 0; i < poly_n; i++)
        (void)ensure_record(cpu, s3 + k_xy[i], i, &link_native, &attached);
}

/* 0x8001EA98, a linked quad's halves: a3 = MAC0(v0, v1, v2) (0x8001EA88), t0 = MAC0(v2, v1, v3) (0x8001EA94). One
 * half facing away drops a corner (0x8001EAAC / 0x8001EAE4), both empty the packet (0x8001E804). */
static void halves(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_HALVES]++;
    if (!enabled || !poly_valid || poly_n != 4)
        return;
    if (face_on && poly_clamped && poly_proj) {
        const double d0 = det3(&proj[0], &proj[1], &proj[2]), d1 = det3(&proj[2], &proj[1], &proj[3]);
        if (d0 != 0)
            cpu->gpr[7] = d0 > 0 ? 1u : (uint32_t)-1;
        if (d1 != 0)
            cpu->gpr[8] = d1 > 0 ? 1u : (uint32_t)-1;
        halved++;
    }
    const int a = (int32_t)cpu->gpr[7] >= 0, b = (int32_t)cpu->gpr[8] >= 0;
    if (!b) /* second half away: triangle v0 v1 v2 (or nothing) */
        poly_slots = 3;
    else if (!a) { /* first half away: v2 v1 v3 moved down into slots 0..2 */
        poly_slots = 3;
        poly_order[0] = 2, poly_order[1] = 1, poly_order[2] = 3;
    }
}

/* 0x8001EB48 jal 0x8001F498: a polygon that passes the size test is not drawn from this packet but subdivided later
 * from it (source a0 = s3-0x34, or s3-0x28 for a triangle). Every corner of the source needs a record, near or not:
 * pieces the GPU's size limit rejects are drawn from their projections, and a piece without one leaves a hole. */
static void size_test(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_SIZE]++;
    if (!enabled || !poly_valid)
        return;
    /* mfhi t7 at 0x8001EB44: s3 after a triangle (0x8001E7E0), 0 after a quad (0x8001EA1C). */
    const uint32_t pkt = cpu->gpr[19] - (cpu->gpr[15] ? 0x28u : 0x34u);
    sf2_scene_sub_source(pkt, poly_slots, poly_order);
    for (unsigned i = 0; i < poly_slots; i++)
        (void)ensure_record(cpu, pkt + k_xy[i], poly_order[i], &queued_native, &queued_attached);
}

/* 0x8001EB50 / 0x8001EB78 (beq v0,zero): v0 = 0 keeps the linked packet; otherwise it is queued for subdivision,
 * which empties it and builds the pieces from the clamped midpoints. Keep a polygon with a corner nearer than H/2
 * whole: the GPU draws it from the records and clips it at the camera plane. */
static void no_split(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_NOSPLIT]++;
    if (!enabled || !whole_on || !poly_valid || !cpu->gpr[2])
        return;
    if (poly_near == 2)
        cpu->gpr[2] = 0, unsplit++;
    /* Every other polygon the size test passes is kept whole too when the GPU corrects texture perspective: the
     * pieces' screen-midpoint corners bent and broke near walls and floors at every piece edge, and the bends moved
     * with the camera (GULAG tile walls; SF1 SUBWAY, ported from SF1 37aed5d). The cutters (quad 0x8001F7C4, triangle
     * 0x80020E44) run no GTE command: their only cop2 use is MAC1/MAC2 as scratch and SXY loads for the recursive
     * size test, so a whole polygon loses no shading. size_test attached a record to every corner, so one past the
     * GPU's size limit is drawn from its projection. A polygon with a clamped corner is kept whole too
     * (whole_clamped): in SF3 that once made the Tokyo corridor painting flash dark, which SF1 has not shown. */
    else if (whole_all && (!poly_clamped || whole_clamped) && gte_geometry_correction_enabled())
        cpu->gpr[2] = 0, unsplit_all++, unsplit_clamped += (uint32_t)poly_clamped;
}

/* Object renderer (0x800188E0): RTPT at 0x80018A60, SXY0-2 stored to s3+8/+0x14/+0x20, V0-V2 still in GTE data 0-5
 * at 0x80018BA0. */
static void object_tri(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    fire[F_OBJ]++;
    if (!enabled)
        return;
    const uint32_t s3 = cpu->gpr[19];
    uint32_t w[3];
    int sat = 0;
    for (unsigned i = 0; i < 3; i++)
        sat |= saturated(w[i] = psx_mod_read_word(s3 + k_xy[i]));
    if (!sat)
        return;
    const uint32_t* d = cpu->gte_data;
    const double h = (uint16_t)cpu->gte_ctrl[26];
    for (unsigned i = 0; i < 3; i++) {
        PGXPProjection have;
        if (pgxp_load_projection(s3 + k_xy[i], w[i], &have)) {
            obj_native++;
            continue;
        }
        const Proj p = project_v(cpu, lo16(d[2 * i]), hi16(d[2 * i]), lo16(d[2 * i + 1]));
        attached_obj += (uint32_t)psx_mod_pgxp_attach_projection(s3 + k_xy[i], w[i], (float)p.x, (float)p.y,
                                                                 (float)p.z, (float)(h / 2));
    }
}

/* Subdivision (quad 0x8001F7C4 and triangle 0x80020E44, recursive): splits a near textured polygon (source packet a0,
 * emptied by sb zero,3(a0) at 0x8001F838) into sub-quads whose corners are the source corners, edge midpoints and the
 * centre, built from the clamped SX/SY, so they carry no projection. At each sub-quad link (sw s3,0(a1)) place every
 * new corner on the source by its texture coordinates (the game halves those the same way) and attach the weighted
 * mix of the source records: homogeneous coordinates are linear in 3D. Every sub-quad gets records, clamped or not:
 * a big one is subdivided again with itself as the source, and one the GPU's size limit would reject is drawn from
 * its projection, which needs a record on every corner, or a hole opens beside the camera.
 * With geometry correction on, a new corner in front of the camera is also placed where perspective puts it
 * (psx_mod_pgxp_place_vertex), within place_max pixels of the game's screen midpoint: straight lines in a texture
 * then stay straight across the pieces (SF3: the Tokyo corridor painting wobbled). */
static uint32_t sub_attached, sub_skipped, sub_nosrc, sub_unrec, sub_placed, sub_far;
/* The last sub-quad link handled, and which of its corners were placed: sf2_scene.c's hook at the same store asks,
 * whichever of the two plugins runs first (sf2_subdiv_corner_placed). Forgotten at every vblank, so a later frame
 * that rebuilds the same sub-quad in the same packet slot is handled again. */
static struct { uint32_t s3, a0, w[4]; uint8_t placed[4]; int valid; } s_last;
static int place_on = 1;   /* mod_cmd sf2_near p0 / p1 */
static int partial_on = 1; /* mod_cmd sf2_near r0 / r1: records from a partly recorded source */
static int place_max = 8;  /* packet px; mod_cmd sf2_near m<px> */
static int32_t gpu_x11(uint32_t w) { return (int32_t)(w << 21) >> 21; }
static int32_t gpu_y11(uint32_t w) { return (int32_t)(w << 5) >> 21; }
static int gpu_saturated(uint32_t w) { /* a packet word (y at bit 16) */
    const int32_t x = gpu_x11(w), y = gpu_y11(w);
    return x == -1024 || x == 1023 || y == -1024 || y == 1023;
}
static void sub_quad(struct CPUState* cpu, uint32_t pc) {
    static const uint32_t uv[4] = {0xC, 0x18, 0x24, 0x30};
    const uint32_t a0 = cpu->gpr[4], s3 = cpu->gpr[19];
    uint32_t words[4];
    for (unsigned i = 0; i < 4; i++)
        words[i] = psx_mod_read_word(s3 + k_xy[i]);
    if (s_last.valid && s_last.s3 == s3 && s_last.a0 == a0 && !memcmp(s_last.w, words, sizeof words))
        return; /* already handled at this store */
    s_last.valid = 1, s_last.s3 = s3, s_last.a0 = a0;
    memcpy(s_last.w, words, sizeof words);
    memset(s_last.placed, 0, sizeof s_last.placed);
    fire[pc >= 0x80020E44u ? F_SUBT : F_SUBQ]++;
    if (!enabled || !subrec_on)
        return;
    const int quad = (psx_mod_read_word(a0 + 4) >> 24 & 8) != 0;
    /* A source corner without a record gives none to the new corners built from it; those built from the others
     * still get theirs (SF3: returning for the whole piece left a dark crack along a near helicopter rotor blade). */
    PGXPProjection src[4];
    double su[4], sv[4], dx[4], dy[4];
    int drawn[4]; /* where the GPU draws the source corner, in front of the camera */
    int has[4], nhas = 0;
    float nz = 0;
    const int place = place_on && gte_geometry_correction_enabled();
    for (unsigned i = 0; i < 4; i++) {
        const unsigned k = (i == 3 && !quad) ? 0 : i; /* a triangle has no 4th corner (weight 0) */
        const uint32_t w = psx_mod_read_word(a0 + k_xy[k]);
        has[i] = pgxp_load_projection(a0 + k_xy[k], w, &src[i]);
        if (!has[i])
            memset(&src[i], 0, sizeof src[i]);
        else if (!nhas++)
            nz = src[i].near_z;
        const uint16_t t = psx_mod_read_half(a0 + uv[k]);
        su[i] = t & 0xff, sv[i] = t >> 8;
        int32_t x16 = gpu_x11(w) * 65536, y16 = gpu_y11(w) * 65536;
        drawn[i] = place && has[i] && !gpu_saturated(w) && src[i].z >= src[i].near_z;
        if (drawn[i])
            (void)pgxp_peek_precise_vertex(a0 + k_xy[k], w, gpu_x11(w), gpu_y11(w), &x16, &y16);
        dx[i] = x16, dy[i] = y16;
    }
    if (nhas < (quad ? 4 : 3)) {
        sub_nosrc++;
        if (!partial_on)
            nhas = 0;
    }
    if (!nhas)
        return;
    for (unsigned i = 0; i < 4; i++) {
        const uint16_t t = psx_mod_read_half(s3 + uv[i]);
        const double u = t & 0xff, v = t >> 8;
        /* Candidate positions as weights on the source corners: the 3x3 lattice for a quad; corners, edge midpoints
         * and centre for a triangle. */
        static const double qw[9][4] = {{1, 0, 0, 0},   {.5, .5, 0, 0}, {0, 1, 0, 0},  {.5, 0, .5, 0},     {.25, .25, .25, .25},
                                        {0, .5, 0, .5}, {0, 0, 1, 0},   {0, 0, .5, .5}, {0, 0, 0, 1}};
        static const double tw[8][4] = {{1, 0, 0, 0},   {0, 1, 0, 0},   {0, 0, 1, 0},          {.5, .5, 0, 0},
                                        {0, .5, .5, 0}, {.5, 0, .5, 0}, {1 / 3., 1 / 3., 1 / 3., 0}, {.5, .25, .25, 0}};
        const double(*cw)[4] = quad ? qw : tw;
        const int nc = quad ? 9 : 8;
        double best = 1e9, second = 1e9;
        int bi = 0;
        for (int c = 0; c < nc; c++) {
            const double eu = cw[c][0] * su[0] + cw[c][1] * su[1] + cw[c][2] * su[2] + cw[c][3] * su[3];
            const double ev = cw[c][0] * sv[0] + cw[c][1] * sv[1] + cw[c][2] * sv[2] + cw[c][3] * sv[3];
            const double d = fabs(eu - u) + fabs(ev - v);
            if (d < best)
                second = best, best = d, bi = c;
            else if (d < second)
                second = d;
        }
        if (best > 2 || second < best + 1) { /* degenerate texture mapping: cannot place it */
            sub_skipped++;
            continue;
        }
        const double* w = cw[bi];
        int recorded = 1;
        for (unsigned j = 0; j < 4; j++)
            recorded &= w[j] <= 0 || has[j];
        if (!recorded) {
            sub_unrec++;
            continue;
        }
        double x = 0, y = 0, z = 0, px = 0, py = 0, wz = 0;
        int front = 1;
        for (unsigned j = 0; j < 4; j++) {
            x += w[j] * src[j].x, y += w[j] * src[j].y, z += w[j] * src[j].z;
            if (w[j] > 0) {
                front &= drawn[j];
                px += w[j] * src[j].z * dx[j], py += w[j] * src[j].z * dy[j], wz += w[j] * src[j].z;
            }
        }
        const uint32_t word = words[i];
        /* Only near the game's own corner: next to the camera the two part by hundreds of pixels, and the game keeps
         * or drops each piece by its own corners (SF3: holes beside the camera otherwise). */
        if (place && front && wz > 0) {
            const int32_t x16 = (int32_t)lround(px / wz), y16 = (int32_t)lround(py / wz);
            const int32_t lim = place_max * 65536;
            if (labs((long)x16 - (long)gpu_x11(word) * 65536) <= lim && labs((long)y16 - (long)gpu_y11(word) * 65536) <= lim) {
                psx_mod_pgxp_place_vertex(s3 + k_xy[i], word, x16, y16, (float)z);
                s_last.placed[i] = 1;
                sub_placed++;
            } else
                sub_far++;
        }
        sub_attached += (uint32_t)psx_mod_pgxp_attach_projection(s3 + k_xy[i], word, (float)x, (float)y, (float)z, nz);
    }
}

/* Test runs: "b<N>" pauses the host at this package's N-th vblank (debug server host_pause on=0 resumes), so on/off
 * captures land on the same guest frame; the debug server's own pause lands a few frames late. Inert otherwise. */
extern int psx_host_pause_push(const char* reason);
static uint64_t vbl, brk;
/* sf2_scene.c, at the same sub-quad link (pc): was corner i of sub-quad s3 placed at its projection? It is drawn
 * there then, so the in-betweens take the corner's homogeneous mix too. */
int sf2_subdiv_corner_placed(struct CPUState* cpu, uint32_t pc, int i) {
    sub_quad(cpu, pc);
    return i >= 0 && i < 4 && s_last.placed[i];
}

static void vblank(void) {
    vbl++;
    s_last.valid = 0;
    if (brk && vbl >= brk) {
        brk = 0;
        (void)psx_host_pause_push("sf2_near break");
    }
}
static int command(const char* args, char* reply, int cap) {
    if (args && args[0] == 'b')
        brk = (uint64_t)strtoull(args + 1, NULL, 10);
    if (args && (args[0] == '0' || args[0] == '1')) {
        enabled = args[0] == '1';
        psx_mod_set_near_clip(enabled);
    }
    if (args && args[0] == 'z') {
        memset(fire, 0, sizeof fire);
        mm_x = ir_clamped = 0;
        near_polys = kept = kept_linked = behind = dropped_far = bgez = refaced = halved = unsplit = 0;
        link_native = attached = queued_native = queued_attached = obj_native = attached_obj = checked = mismatched = 0;
        sub_attached = sub_skipped = sub_nosrc = sub_unrec = sub_placed = sub_far = 0;
    }
    if (args && args[0] == 'k' && (args[1] == '0' || args[1] == '1'))
        keep_on = args[1] == '1';
    if (args && args[0] == 'f' && (args[1] == '0' || args[1] == '1'))
        face_on = args[1] == '1';
    if (args && args[0] == 'q' && (args[1] == '0' || args[1] == '1'))
        subrec_on = args[1] == '1';
    if (args && args[0] == 'n' && (args[1] == '0' || args[1] == '1'))
        whole_on = args[1] == '1';
    if (args && args[0] == 'w' && (args[1] == '0' || args[1] == '1'))
        whole_all = args[1] == '1';
    if (args && args[0] == 'c' && (args[1] == '0' || args[1] == '1'))
        whole_clamped = args[1] == '1';
    if (args && args[0] == 'p' && (args[1] == '0' || args[1] == '1'))
        place_on = args[1] == '1';
    if (args && args[0] == 'r' && (args[1] == '0' || args[1] == '1'))
        partial_on = args[1] == '1';
    if (args && args[0] == 'm' && args[1] >= '0' && args[1] <= '9')
        place_max = atoi(args + 1);
    return snprintf(reply, (size_t)cap,
                    "{\"enabled\":%d,\"near_clip\":%d,\"fire\":{\"poly\":%u,\"facing\":%u,\"link\":%u,\"halves\":%u,"
                    "\"size\":%u,\"nosplit\":%u,\"subq\":%u,\"subt\":%u,\"obj\":%u},\"near\":%u,\"kept\":%u,\"kept_linked\":%u,\"behind\":%u,"
                    "\"dropped_far\":%u,\"bgez\":%u,\"refaced\":%u,\"halved\":%u,\"unsplit\":%u,\"unsplit_all\":%u,\"unsplit_clamped\":%u,\"whole_all\":%d,\"whole_clamped\":%d,\"link_native\":%u,"
                    "\"attached\":%u,\"queued_native\":%u,\"queued\":%u,\"obj_native\":%u,\"obj\":%u,\"checked\":%u,"
                    "\"mismatched\":%u,\"kx\":%.4f,\"sub\":%u,\"placed\":%u,\"far\":%u,\"subskip\":%u,\"nosrc\":%u,"
                    "\"unrec\":%u,\"place\":%d,\"partial\":%d,\"max\":%d,\"h\":%u,\"vbl\":%llu,\"keep\":%d,\"face\":%d,\"whole\":%d,\"mm_x\":%u,\"ir_clamped\":%u,\"mm_last\":[%.1f,%.1f,%.1f,%.1f,%.1f,%.0f]}",
                    enabled, psx_mod_near_clip_enabled(), fire[F_POLY], fire[F_FACING], fire[F_LINK], fire[F_HALVES],
                    fire[F_SIZE], fire[F_NOSPLIT], fire[F_SUBQ], fire[F_SUBT], fire[F_OBJ], near_polys, kept, kept_linked, behind,
                    dropped_far, bgez, refaced, halved, unsplit, unsplit_all, unsplit_clamped, whole_all, whole_clamped, link_native, attached, queued_native, queued_attached,
                    obj_native, attached_obj, checked, mismatched, kx, sub_attached, sub_placed, sub_far, sub_skipped,
                    sub_nosrc, sub_unrec, place_on, partial_on, place_max, last_h, (unsigned long long)vbl, keep_on, face_on, whole_on, mm_x, ir_clamped, mm_last[0], mm_last[1], mm_last[2], mm_last[3], mm_last[4], mm_last[5]);
}
static void activate(void) {
    const char* e = getenv("SF2_NEAR_CLIP");
    enabled = !e || e[0] != '0';
    psx_mod_set_near_clip(enabled);
    const char* w = getenv("SF2_SUBDIV_WHOLE"); /* A/B: 0 = split polygons with no corner near the camera */
    whole_all = !w || w[0] != '0';
    const char* wc = getenv("SF2_SUBDIV_WHOLE_CLAMPED"); /* A/B: 0 = split polygons with a clamped corner */
    whole_clamped = !wc || wc[0] != '0';
    const char* p = getenv("SF2_SUBDIV_PLACE"); /* A/B: 0 = the game's screen-space corners */
    place_on = !p || p[0] != '0';
    const char* r = getenv("SF2_SUBDIV_PARTIAL"); /* A/B: 0 = no records from a partly recorded source */
    partial_on = !r || r[0] != '0';
    const char* m = getenv("SF2_SUBDIV_PLACE_MAX");
    if (m && m[0] >= '0' && m[0] <= '9')
        place_max = atoi(m);
    const char* dbg = getenv("SF2_NEAR_DEBUG"); /* test runs: space-separated k0/f0/n0/p0/r0 */
    char tmp[8];
    for (const char* q = dbg; q && *q;) {
        while (*q == ' ')
            q++;
        size_t n = strcspn(q, " ");
        if (n && n < sizeof tmp && q[0] != '0' && q[0] != '1' && q[0] != 'b' && q[0] != 'z') {
            char r[8];
            memcpy(tmp, q, n), tmp[n] = 0;
            (void)command(tmp, r, 0);
        }
        q += n;
    }
    fprintf(stdout, "sf2: near wall drawing %s (sf2.enhancement.near-clip 1.0)\n", enabled ? "on" : "off");
    fflush(stdout);
}
PSX_MOD_CONSTRUCTOR(sf2_register_near_clip) {
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_vblank_plugin(ID, vblank);
    (void)psx_mod_register_instruction_plugin(ID, 0x8001E60Cu, 0x05600077u, polygon);  /* bltz t3 (flag-sum drop) */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001E6ACu, 0x05E002A8u, facing);   /* bltz t7 (NCLIP facing) */
    static const uint32_t links[3] = {0x8001E7D8u, 0x8001E958u, 0x8001E988u};
    for (unsigned i = 0; i < 3; i++)
        (void)psx_mod_register_instruction_plugin(ID, links[i], 0xAD130000u, link); /* sw s3,0(t0) */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001EA98u, 0x00000000u, halves);    /* nop after 2nd NCLIP */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001EB48u, 0x0C007D26u, size_test); /* jal 0x8001F498 */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001EB50u, 0x10400003u, no_split);  /* beq v0,zero */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001EB78u, 0x1040FF1Du, no_split);  /* beq v0,zero */
    (void)psx_mod_register_instruction_plugin(ID, 0x80018BA0u, 0x31E10020u, object_tri); /* andi at,t7,0x20 */
    static const uint32_t subs[6] = {0x800202B4u, 0x80020360u, 0x8002040Cu, 0x800204C0u, 0x80021200u, 0x800212ACu};
    for (unsigned i = 0; i < 6; i++)
        (void)psx_mod_register_instruction_plugin(ID, subs[i], 0xACB30000u, sub_quad); /* sw s3,0(a1) */
    (void)psx_mod_register_command("sf2_near", command);
}
