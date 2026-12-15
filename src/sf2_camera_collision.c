/* Syphon Filter 2: camera wall collision (port of Syphon Filter 3's sf3_camera_collision.c, final behaviour with
 * every fix SF3 needed: exact crossings, renderer faces near the camera, objects but not carried ones, easing that
 * follows the game's walk bob, pacing in even steps, prediction expiry, no in-out reversals, Steady option).
 *
 * The game's follow camera passes through walls. This keeps the final render-space eye in front of the walls
 * between the follow pivot and the eye. Only the eye the renderer uses is moved, after the game has finished its
 * camera update for the frame; SF2_CAMERA_COLLISION=0 makes every hook return before touching anything.
 *
 * Every site was found in SF2 by instruction pattern (syphon-filter-engine find_sites.py, then the code around it
 * compared with SF3's side by side) and is registered on its exact SF2 word. Disc 2's boot EXE is byte-identical.
 *   0x8008F0D4 jal 0x800B5C30 (0C02D70C)  SF3 0x80091918  actor collision call, a0 = actor: record the node whose
 *                                          model ([actor+8]+0xC) is the followed one. Same code shape as SF3.
 *   0x8003109C jal 0x80024D48 (0C009352)  SF3 0x80031B64  copy of the final camera transform into the render node,
 *                                          s1 = 0x80129F2C for the primary view (SF3 0x8012D120): snapshot the follow
 *                                          actor's face list (node+0x28; face +4 next, +0x1A flags, +0x1C count,
 *                                          +0x20.. vertex pointers, stores read at SF2 0x8001F020..F05C) and the pivot.
 *   0x8001E60C bltz t3 (05600077)          SF3 0x8001ED80  every world polygon (see render_face). Shared with
 *                                          sf2.near-clip, which may clear t3 there; this hook only reads.
 *   0x800188E0 addiu sp,-0x6C (27BDFF94)   SF3 0x80018D28  object renderer entry; caller s4 = instance, +0x18 holder.
 *   0x80018BA0 andi at,t7,0x20 (31E10020) SF3 0x80018FE8  object triangle (local V0..V2 still in GTE data 0-5).
 *   0x80034CA4 lw ra,0x20(sp) (8FBF0020)  SF3 0x800357C4  end of the camera shake pass: the render-space eye at
 *                                          a0+0x14 is final; the view pointers are at gp+0x96C (SF3 gp+0x9E8).
 *   Follow object 0x801283AC (SF3 0x8012B5A0): [0] = followed model, pivot int32 x,y,z at +4 (game y, up negative).
 *                                          Found by its 0x230-byte clear at 0x801CB1B4 (SF3 0x801BD950) and its table
 *                                          base 0x80128398 + 0x14 in the transform copy loop (SF3 0x8012B58C + 0x14).
 * World and actor face vertices use render Y, opposite the eye transform. No extra guest physics pass is needed.
 * Comments below that name places (Kabul, Tokyo, the men's room, the sewer, slot numbers) are SF3's evidence for
 * each rule; the constants are SF3's, unchanged.
 * Debug server: mod_cmd sf2_camera "" (state), "0"/"1"/"2" (off/on/measure only), "l" (last updates), "v", "m", "y",
 * "s"+"f<n>" (face snapshot), "t0"/"t1" (Steady), "o"/"n" (smoothing), "p<units>" (pacing), "k<units>" (nearest
 * distance), "d" / "d0" / "d1" / "d2" (player kept: last updates / off / drawn / drawn and solid). */
#include "cpu_state.h"
#include "mod_plugins.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FOLLOW 0x801283ACu /* SF3 0x8012B5A0 */
#define VIEWS_GP 0x96Cu     /* gp offset of the two view pointers (SF3 0x9E8) */
#define CAMERA_BLOCK 0x80129F2Cu /* primary final camera transform (SF3 0x8012D120) */
#define ID "sf2.camera-collision"

typedef struct {
    double x, y, z;
} Vec;
static Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vec sub(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static Vec scale(Vec a, double s) { return (Vec){a.x * s, a.y * s, a.z * s}; }
static double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec cross(Vec a, Vec b) {
    return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static int enabled;
static uint32_t follow_node, runs, hits;
static double fraction = 1.0, shown = -1;
static int settle;
static int ram(uint32_t p, uint32_t size) { return !(p & 3) && p >= 0x80000000u && p <= 0x80200000u - size; }
static Vec read_pos(uint32_t p) {
    return (Vec){(int32_t)psx_mod_read_word(p), (int32_t)psx_mod_read_word(p + 4),
                 (int32_t)psx_mod_read_word(p + 8)};
}

static uint32_t seen_actors[64];
static unsigned seen_count;
/* Match the model pointer before using the actor's collision list. */
static void record_actor(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled)
        return;
    uint32_t actor = cpu->gpr[4];
    if (!ram(actor, 12))
        return;
    { /* test aid ('a'): the actors seen here, to compare their records between runs */
        unsigned i = 0;
        while (i < seen_count && seen_actors[i] != actor)
            i++;
        if (i == seen_count && seen_count < 64)
            seen_actors[seen_count++] = actor;
    }
    uint32_t node = psx_mod_read_word(actor + 8);
    if (ram(node, 0x2c) && psx_mod_read_word(node + 12) == psx_mod_read_word(FOLLOW))
        follow_node = node;
}

/* Squared distance from a point to a finite triangle, including its edges. */
static double edge_dist2(Vec point, Vec a, Vec b) {
    Vec edge = sub(b, a), delta = sub(point, a);
    double len2 = dot(edge, edge);
    if (len2 > 0)
        delta = sub(delta, scale(edge, fmax(0, fmin(1, dot(delta, edge) / len2))));
    return dot(delta, delta);
}
static double face_dist2(Vec p, Vec a, Vec b, Vec c, Vec normal) {
    Vec ap = sub(p, a);
    if (dot(cross(sub(b, a), ap), normal) >= 0 && dot(cross(sub(c, b), sub(p, b)), normal) >= 0 &&
        dot(cross(sub(a, c), sub(p, c)), normal) >= 0) {
        double height = dot(normal, ap);
        return height * height / dot(normal, normal);
    }
    return fmin(edge_dist2(p, a, b), fmin(edge_dist2(p, b, c), edge_dist2(p, c, a)));
}

/* Exact pivot->eye segment against one triangle, either side: the fraction of
 * the segment where it passes through the face, or `limit` if it does not. */
static double crossing(Vec pivot, Vec ray, Vec a, Vec b, Vec c, double limit) {
    Vec e1 = sub(b, a), e2 = sub(c, a), p = cross(ray, e2);
    double det = dot(e1, p);
    if (fabs(det) < 1e-9)
        return limit;
    Vec s = sub(pivot, a);
    double u = dot(s, p) / det;
    if (u < 0 || u > 1)
        return limit;
    Vec q = cross(s, e1);
    double v = dot(ray, q) / det;
    if (v < 0 || u + v > 1)
        return limit;
    double t = dot(e2, q) / det;
    return t >= 0 && t < limit ? t : limit;
}

/* Near-plane clearance the camera keeps from real faces (edges included, so a
 * building corner is only as wide as it is). A wall the player stands closer
 * to than that is tolerated at 90% of the player's own distance: pulling the
 * camera onto the player's head for a wall beside them was the sewer
 * regression. Floors and ceilings only count for a real crossing. Earlier
 * versions extended walls past their listed faces, which made the camera snap
 * in at building corners; the renderer faces now cover the camera segment. */
#define MARGIN 40.0
#define LOOKAHEAD 2.0     /* camera updates (0.1 s) */
#define EASE_IN 30.0      /* units per camera update (20/s) towards a nearer wall */
#define EASE_OUT 24.0     /* units per update back out */
#define SETTLE_UPDATES 4  /* updates (0.2 s) before easing back out */
#define LOOKAHEAD2 4.0    /* smoothing 1: anticipate further, so a wall arrives as an ease, not a snap */
#define EASE_IN2 40.0
#define OUT_RATE 6.0      /* units per update: the game camera is pulling out (its walk bob is +-5) */
#define STEADY_OUT 8.0    /* steady camera: at most this many units per update back out (160/s) */
#define STEADY_IN 15.0    /* and in, unless a wall makes it (300/s) */
#define STEADY_HOLD 20    /* updates (1 s) after a wall pull before easing back out */
#define STEADY_AHEAD 8.0  /* updates (0.4 s) of look-ahead for a coming wall */
#define STEADY_EASE 20.0  /* units per update towards it */
/* Pacing. The hard clamp below ("never behind a wall") jumps whenever a wall arrives faster than the easing
 * expected it: walking into a stall of the Washington men's room, the stall front beside the door swept into the
 * ray and the view jumped 84 units in one update; Smooth Motion's in-betweens drew that jump across the near
 * partition and a urinal flashed through it for two frames. So the wall limit is also predicted 1..PACE_STEPS
 * updates ahead (pivot and eye extrapolated, as for the look-ahead). Each prediction is remembered for
 * PACE_MEMORY updates past its due update unless a newer prediction for that update replaces it (one update's
 * prediction often misses while those before and after hit), and the view moves in early enough to reach every
 * remembered wall in even steps: within pace_rate per remaining update of it, or at the even rate it needs when
 * that is further. Only ever pulls in; the hard clamp is unchanged (the stall: max step 84 -> 44). Also with
 * Steady: its look-ahead eases in at most STEADY_EASE per update, so a wall swinging in fast still clamped it
 * 119-124 units in one update (Tokyo slot 8, men's room slot 1, turning right). */
#define PACE_STEPS 6
#define PACE_MEMORY 2
#define PACE_PLANS 32
/* Plans are predictions from the motion of the moment, and the game's camera often stops swinging right after:
 * Tokyo slot 8 turning left, two updates predicted walls of 54-94 three to six updates ahead, every later update
 * predicted none, and the remembered plans still pulled the view 328 -> 94 and held it there for six updates (the
 * real wall came at 134 five updates later). A single update that predicts no wall nearer than the view is common
 * in a real approach (the men's-room stall: the predictions return the next update and the wall comes), two in a
 * row are not: then every plan is forgotten. */
#define PACE_MISSES 2
static double pace_rate = 40.0; /* units per update; debug 'p<units>' (p0 = off), env SF2_CAMERA_PACE */
static struct {
    double wall;
    uint32_t due;
} plans[PACE_PLANS];
static unsigned plan_count, plan_misses;
static int smoothing = 1; /* 0 = the first easing (debug command 'o'), 1 = follows the game camera ('n') */
/* Steady camera (launcher option, off by default): turning in a corridor, the game's own camera pulls in
 * whenever it swings towards a wall and springs back out right after, ~200 units every ~2 s, which reads as
 * the walls and floor shaking. Steady follows the game's distance at a limited rate (in STEADY_IN, out
 * STEADY_OUT per update, after holding STEADY_HOLD updates once a wall pulled it in), so it can stay further out
 * than the game's camera where the extended ray is clear; a wall still clamps it at once. See apply_camera. */
static int steady;
/* SF2 only: the camera never comes nearer the follow pivot (the player's head) than this, unless the game's own camera
 * already is. With SF3's rules alone, backing into a wall or standing against a tree pulled the view to 0-24 units
 * from the pivot: inside the player's head, the player not drawn at all (SF2 measure-only sweep, 2026-12-11: AIRBASE,
 * AIRBASEX tree, CHINBOSS, DISCO, GULAG, GULAG2, HWAY, LABS1, SLUMS2, TRAIN, TRAIN2). At ~40 units the back of the
 * head fills the middle of the screen; nearer, the near plane cuts it away. There the wall is nearer the player than
 * any camera position outside the head, so the view eases to this floor instead of snapping to the wall (it stays
 * behind such a wall, as the original camera was; see `unclearable` in apply_camera). Debug 'k<units>' (k0 = SF3
 * behaviour), env SF2_CAMERA_MIN. What actually removes the whole player that near is the game's own near rule for
 * characters, not the near plane; the floor alone did not keep her drawn (KEEP_DRAWN_SZ below). */
static double min_dist = 48.0;
/* SF2 only: never hide the player where the original camera shows her. The character draw loop (0x80019854) takes
 * each character's depth value from 0x8001AA5C: 3/4 of the view depth (SZ) of the model's origin, [model+0x14] in
 * render space. Below 0x46 the character is drawn see-through (0x8001A378), below 0x25 not at all (0x8001A3A4): the
 * game's own rule for a camera that comes too close. So an eye pulled in by collision can drop the player out of the
 * picture where the game's own camera shows her. AIRBASE (sweep, LF 218, backed against a wall): the game's eye was 73
 * units out (origin SZ 72, depth value 54, drawn), collision eased it to the min_dist floor 48 (SZ 48, value 36) and
 * Lian vanished; at 49 she was drawn. When the game's own eye leaves the player drawn, the view stays far enough out
 * that her origin is at least KEEP_DRAWN_SZ deep (the game's limit is SZ 50; two units for the rounding of the eye),
 * even if that leaves it behind a wall, as the original camera is there. Never pulls in. See keep_drawn_dist. */
#define HIDE_SZ 50.0      /* (3 * SZ) >> 2 < 0x25: the game does not draw the character */
#define KEEP_DRAWN_SZ 52.0
static int keep_drawn = 1; /* debug 'd0'/'d1', env SF2_CAMERA_KEEP_PLAYER=0 (A/B) */
/* The same for the see-through line: where the game's own eye draws the player solid, the view stays far enough out
 * that she stays solid (SF3 has this rule as FADE_DEPTH 96 for its line 70, sf3_camera_collision.c). Keeping her
 * only drawn left her see-through where the original draws her solid: 700-frame wall routes, camera updates drawn
 * see-through where the original draws solid, DISCO 14, SLUMS2 10, AIRBASE 8, TRAIN 4, AIRBASEX 2 (a wall behind her
 * pulls the view in to 48-121 units from the game's 57-164, and the game turns her see-through below SZ 94; the
 * renderer then sets the polygons' semi-transparency bit, 0x8001B20C). Unlike SF3, which only lets the view come
 * nearer the wall (FADE_MARGIN 16) and lets her fade when even that is not enough, the view here stays behind the
 * wall when it has to, as the original camera is there: the player is drawn as in the original. Where the original
 * shows her see-through, see-through is fine and the drawn line above applies. Same bracket and easing as the drawn
 * line. Those routes after this rule: 38 -> 0 updates (hidden 0); the view further out than before on 111 of 1460
 * updates, by 17 units on average (at most 40), and behind a wall the collision camera used to clear on 55 of them
 * (the original camera is behind it too). Three times the view stepped out 3-6 units for one update while the game's
 * eye came in fast (the bracket widening as the player starts to move); no one-frame step-backs with Smooth Motion. */
#define SOLID_SZ 94.0      /* (3 * SZ) >> 2 >= 0x46: the game draws the character solid */
#define KEEP_SOLID_SZ 96.0 /* two units for the rounding of the eye, as KEEP_DRAWN_SZ */
static int keep_solid = 1; /* debug 'd2' (solid) / 'd1' (drawn only, PR #46), env SF2_CAMERA_KEEP_SOLID=0 (A/B) */
#define STEP 8.0
#define MAX_TESTED 1024
/* These faces are valid during actor processing. Keep their geometry until the
 * shake pass publishes the uncorrected eye for this view. The transform read
 * at 80031B64 can already contain the previous frame's correction. */
typedef struct {
    Vec vertices[4];
    unsigned count;
} WallFace;
#define ACTOR_FACES 512
#define SCENE_FACES 1024
static WallFace faces[ACTOR_FACES + SCENE_FACES];
static unsigned face_count, actor_face_count;
static Vec follow_pivot;
static uint32_t follow_model;

/* The actor list only holds faces with a vertex inside a box around the actor
 * (FUN_8001F4C0, half-size [0x801219C0]), so the walls the trailing camera runs
 * into arrive late or not at all. Also gather, from the world renderer, every
 * polygon near the last camera segment. SF2 0x8001E60C (bltz t3, the flag-sum
 * drop; SF3 8001ED80) is passed by each world polygon after its vertices are
 * transformed and before any culling, polygons off screen included. SF2 keeps
 * 12-byte records (SXY, SZ|flag, colour) at v1 from 8-byte sources (VXY, VZ) at
 * s2: corner record pointers t0/t1/t2, and t9 for a quad's fourth when t8 =
 * [v1+0x3B0] < 0; a record's source is s2 + (ptr - v1) / 12 * 8 (as in
 * sf2_near_clip.c). SF2's face-list builder (0x8001ECF4, SF3 8001F4C0) stores the
 * same sources, through the index byte at record +0xB times 8.
 *
 * A wall the camera has backed into is often no longer drawn (it is behind or
 * around the camera), so gathered faces are cached for CACHE_AGE updates
 * (3 s), keyed by their vertex addresses, over an area REACH around the
 * camera segment: the wall was drawn while the camera approached it. */
#define CACHE_SLOTS 4096 /* open addressing; power of two */
#define CACHE_AGE 60
#define REACH 512.0
#define OBJECT_AGE 10 /* updates (0.5 s): objects such as doors can move */
typedef struct {
    uint32_t key[3], seen, object;
    WallFace face;
} CacheEntry;
static CacheEntry cache[CACHE_SLOTS];
static uint32_t updates = 1; /* camera update counter; 0 marks an empty slot */
static int box_valid;
static Vec box_lo, box_hi;

static volatile int clear_request;
static int cache_live(const CacheEntry* e) {
    return e->seen && updates - e->seen <= (e->object ? OBJECT_AGE : CACHE_AGE);
}
static void cache_clear(void) { memset(cache, 0, sizeof cache); }
static Vec read_vertex(uint32_t p) {
    return (Vec){(int16_t)psx_mod_read_half(p), (int16_t)psx_mod_read_half(p + 2), (int16_t)psx_mod_read_half(p + 4)};
}
static int16_t lo16(uint32_t w) { return (int16_t)(w & 0xFFFFu); }
static int16_t hi16(uint32_t w) { return (int16_t)(w >> 16); }
static double cam_r[9], cam_t[3], cam_n2[3];
static int yaw_ring[64];
static uint32_t yaw_count;
static int cam_valid;
static uint32_t object_faces, world_faces, bad_records;
static void cache_add(const WallFace* f, uint32_t k0, uint32_t k1, uint32_t k2, uint32_t object) {
    Vec lo = f->vertices[0], hi = lo;
    for (unsigned j = 1; j < f->count; j++) {
        Vec v = f->vertices[j];
        lo = (Vec){fmin(lo.x, v.x), fmin(lo.y, v.y), fmin(lo.z, v.z)};
        hi = (Vec){fmax(hi.x, v.x), fmax(hi.y, v.y), fmax(hi.z, v.z)};
    }
    if (hi.x < box_lo.x || lo.x > box_hi.x || hi.y < box_lo.y || lo.y > box_hi.y || hi.z < box_lo.z ||
        lo.z > box_hi.z)
        return;
    uint32_t h = (k0 * 0x9E3779B1u) ^ (k1 * 0x85EBCA77u) ^ (k2 * 0xC2B2AE3Du);
    for (unsigned probe = 0; probe < 32; probe++) {
        CacheEntry* e = &cache[(h + probe) & (CACHE_SLOTS - 1)];
        int same = e->seen && e->key[0] == k0 && e->key[1] == k1 && e->key[2] == k2;
        if (same || !cache_live(e)) {
            e->key[0] = k0, e->key[1] = k1, e->key[2] = k2;
            e->face = *f; /* refresh: a moving polygon keeps its latest position */
            e->seen = updates;
            e->object = object;
            return;
        }
    }
}
static void render_face(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled || !box_valid)
        return;
    { /* the world renderer's GTE matrix is the camera's (with rows scaled) */
        const uint32_t* c = cpu->gte_ctrl;
        const double r[9] = {lo16(c[0]), hi16(c[0]), lo16(c[1]), hi16(c[1]), lo16(c[2]), hi16(c[2]),
                             lo16(c[3]), hi16(c[3]), lo16(c[4])};
        if (r[0] != cam_r[0] || r[2] != cam_r[2]) /* debug 'y': view yaw per change, 0.01 degree */
            yaw_ring[yaw_count++ & 63] = (int)lround(atan2(r[2], r[0]) * 18000.0 / 3.14159265358979);
        memcpy(cam_r, r, sizeof r);
        cam_t[0] = (int32_t)c[5], cam_t[1] = (int32_t)c[6], cam_t[2] = (int32_t)c[7];
        for (int i = 0; i < 3; i++)
            cam_n2[i] = r[3 * i] * r[3 * i] + r[3 * i + 1] * r[3 * i + 1] + r[3 * i + 2] * r[3 * i + 2];
        cam_valid = cam_n2[0] > 1 && cam_n2[1] > 1 && cam_n2[2] > 1;
    }
    /* SF2: t0/t1/t2 (and t9 for a quad, t8 = [v1+0x3B0] < 0) point at 12-byte records from v1; their sources
     * are 8 bytes each from s2 (see the comment above). */
    const uint32_t v1 = cpu->gpr[3], s2 = cpu->gpr[18];
    const uint32_t ptr[4] = {cpu->gpr[8], cpu->gpr[9], cpu->gpr[10], cpu->gpr[25]};
    uint32_t addr[4];
    WallFace f;
    f.count = (int32_t)cpu->gpr[24] < 0 ? 4 : 3;
    for (unsigned j = 0; j < f.count; j++) {
        if (ptr[j] < v1 || (ptr[j] - v1) % 12u) {
            bad_records++;
            return; /* not a record of this cell */
        }
        addr[j] = s2 + (ptr[j] - v1) / 12u * 8u;
        f.vertices[j] = read_vertex(addr[j]);
    }
    world_faces++;
    cache_add(&f, addr[0], addr[1], addr[2], 0);
}

/* Second renderer (FUN_80018xxx, scenery objects: rock passages, props). Its
 * RTPT at 80018EA4 leaves the triangle's local vertices in GTE data 0-5 and
 * the object's view matrix in the GTE control registers at 80018FE8. The
 * world renderer's matrix (saved by render_face) is the camera's own, so
 * world = M^-1 (view - Tc); M's rows are the camera
 * rotation scaled per axis (lengths ~27700, ~23100, ~4100 observed).
 *
 * The same renderer draws the objects characters carry (a held gun): entry
 * 80018D28, instance in the caller's s4, its +0x18 = the character holding it
 * (0 for a free object such as a crate or door; see sf2_character_geometry.c).
 * Those are not scenery (characters themselves are not collected either).
 * Walking off the ledge in the companion save (slot 8), the player's rifle
 * was drawn 160-190 units from the follow pivot (outside the own-polygon
 * radius below), so it was cached for OBJECT_AGE; the pivot then came to rest
 * among the cached rifle triangles and the ray crossed one 38 units from the
 * pivot: wall limit 0, the camera inside the body for about 1 s. */
static int attached_object; /* the object being drawn is carried by a character */
static void object_begin(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    const uint32_t instance = cpu->gpr[20];
    attached_object = ram(instance, 0x1c) && psx_mod_read_word(instance + 0x18) != 0;
}
static void object_face(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!enabled || !box_valid || !cam_valid || attached_object)
        return;
    const uint32_t* c = cpu->gte_ctrl;
    const uint32_t* d = cpu->gte_data;
    double r[9] = {lo16(c[0]), hi16(c[0]), lo16(c[1]), hi16(c[1]), lo16(c[2]), hi16(c[2]), lo16(c[3]), hi16(c[3]),
                   lo16(c[4])};
    WallFace f;
    f.count = 3;
    for (unsigned j = 0; j < 3; j++) {
        const double x = lo16(d[2 * j]), y = hi16(d[2 * j]), z = lo16(d[2 * j + 1]);
        const double view[3] = {(r[0] * x + r[1] * y + r[2] * z) / 4096 + (int32_t)c[5] - cam_t[0],
                                (r[3] * x + r[4] * y + r[5] * z) / 4096 + (int32_t)c[6] - cam_t[1],
                                (r[6] * x + r[7] * y + r[8] * z) / 4096 + (int32_t)c[7] - cam_t[2]};
        /* M = S*Q (rows scaled by the game's projection), so
         * w = sum_i m_i * (view_i - T_i) * 4096 / |m_i|^2. */
        const double k0 = view[0] * 4096 / cam_n2[0], k1 = view[1] * 4096 / cam_n2[1],
                     k2 = view[2] * 4096 / cam_n2[2];
        f.vertices[j] = (Vec){cam_r[0] * k0 + cam_r[3] * k1 + cam_r[6] * k2, cam_r[1] * k0 + cam_r[4] * k1 + cam_r[7] * k2,
                              cam_r[2] * k0 + cam_r[5] * k1 + cam_r[8] * k2};
    }
    /* Skip the followed character's own polygons (they surround the pivot). */
    for (unsigned j = 0; j < 3; j++) {
        Vec dv = sub(f.vertices[j], follow_pivot);
        if (dot(dv, dv) < 160.0 * 160.0)
            return;
    }
    uint32_t key[3];
    for (unsigned j = 0; j < 3; j++)
        key[j] = (uint32_t)((int32_t)lround(f.vertices[j].x) >> 2) * 73856093u ^
                 (uint32_t)((int32_t)lround(f.vertices[j].y) >> 2) * 19349663u ^
                 (uint32_t)((int32_t)lround(f.vertices[j].z) >> 2) * 83492791u;
    object_faces++;
    cache_add(&f, key[0], key[1], key[2], 1);
}

static void collect_faces(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (cpu->gpr[17] != CAMERA_BLOCK)
        return;
    uint32_t node = follow_node;
    follow_node = 0;
    face_count = 0;
    follow_model = 0;
    uint32_t model = psx_mod_read_word(FOLLOW);
    if (!enabled || !node || !model || psx_mod_read_word(node + 12) != model) {
        fraction = 1;
        shown = -1;
        box_valid = 0;
        return;
    }
    follow_model = model;
    follow_pivot = read_pos(FOLLOW + 4);
    follow_pivot.y = -follow_pivot.y;
    uint32_t face = psx_mod_read_word(node + 0x28);
    for (unsigned i = 0; face && i < ACTOR_FACES; ++i) {
        if (!ram(face, 0x30))
            break;
        unsigned n = psx_mod_read_word(face + 0x1c);
        if ((n == 3 || n == 4) && !(psx_mod_read_half(face + 0x1a) & 0x3ff0)) {
            WallFace* wall = &faces[face_count];
            unsigned j = 0;
            for (; j < n; j++) {
                uint32_t p = psx_mod_read_word(face + 0x20 + j * 4);
                if (!ram(p, 6))
                    break;
                wall->vertices[j] = (Vec){(int16_t)psx_mod_read_half(p), (int16_t)psx_mod_read_half(p + 2),
                                          (int16_t)psx_mod_read_half(p + 4)};
            }
            if (j == n) {
                wall->count = n;
                face_count++;
            }
        }
        face = psx_mod_read_word(face + 4);
    }
    actor_face_count = face_count;
    /* Cached renderer faces near the last camera segment. */
    for (unsigned i = 0; i < CACHE_SLOTS && face_count < ACTOR_FACES + SCENE_FACES; i++) {
        if (!cache_live(&cache[i]))
            continue;
        const WallFace* f = &cache[i].face;
        Vec lo = f->vertices[0], hi = lo;
        for (unsigned j = 1; j < f->count; j++) {
            Vec v = f->vertices[j];
            lo = (Vec){fmin(lo.x, v.x), fmin(lo.y, v.y), fmin(lo.z, v.z)};
            hi = (Vec){fmax(hi.x, v.x), fmax(hi.y, v.y), fmax(hi.z, v.z)};
        }
        /* Near the pivot: within one camera distance plus a margin. */
        const double r = 1000;
        if (hi.x < follow_pivot.x - r || lo.x > follow_pivot.x + r || hi.y < follow_pivot.y - r ||
            lo.y > follow_pivot.y + r || hi.z < follow_pivot.z - r || lo.z > follow_pivot.z + r)
            continue;
        faces[face_count++] = *f;
    }
}

/* How far along pivot->eye (0..1) the camera may go: stop at the first face
 * the segment really crosses, then back off until the camera is MARGIN units
 * from every wall (a wall the player is already closer to is tolerated at 0.9x
 * her own distance). */
static double clear_limit(Vec pivot, Vec ray) {
    const double len = sqrt(dot(ray, ray));
    double limit = 1;
    for (unsigned i = 0; i < face_count; ++i) {
        const Vec* v = faces[i].vertices;
        limit = crossing(pivot, ray, v[0], v[1], v[2], limit);
        if (faces[i].count == 4)
            limit = crossing(pivot, ray, v[0], v[2], v[3], limit);
    }
    static struct {
        Vec a, b, c, n;
        double need2;
    } near[MAX_TESTED];
    unsigned near_count = 0;
    const Vec eye = add(pivot, ray);
    const Vec lo = {fmin(pivot.x, eye.x) - MARGIN, fmin(pivot.y, eye.y) - MARGIN, fmin(pivot.z, eye.z) - MARGIN};
    const Vec hi = {fmax(pivot.x, eye.x) + MARGIN, fmax(pivot.y, eye.y) + MARGIN, fmax(pivot.z, eye.z) + MARGIN};
    for (unsigned i = 0; i < face_count; ++i) {
        const Vec* v = faces[i].vertices;
        for (unsigned k = 1; k + 1 < faces[i].count && near_count < MAX_TESTED; k++) {
            Vec a = v[0], b = v[k], c = v[k + 1]; /* (0,1,2), and (0,2,3) for a quad */
            Vec n = cross(sub(b, a), sub(c, a));
            double n2 = dot(n, n);
            if (n2 < 1 || n.y * n.y > 0.8 * n2) /* floors and flat ceilings; slopes count */
                continue;
            if (fmax(a.x, fmax(b.x, c.x)) < lo.x || fmin(a.x, fmin(b.x, c.x)) > hi.x ||
                fmax(a.y, fmax(b.y, c.y)) < lo.y || fmin(a.y, fmin(b.y, c.y)) > hi.y ||
                fmax(a.z, fmax(b.z, c.z)) < lo.z || fmin(a.z, fmin(b.z, c.z)) > hi.z)
                continue;
            near[near_count].a = a, near[near_count].b = b, near[near_count].c = c, near[near_count].n = n;
            near[near_count++].need2 = fmin(MARGIN * MARGIN, 0.81 * face_dist2(pivot, a, b, c, n));
        }
    }
    double t = limit < 1 ? limit - STEP / len : 1;
    for (; t > 0; t -= STEP / len) {
        const Vec at = add(pivot, scale(ray, t));
        unsigned j = 0;
        while (j < near_count && face_dist2(at, near[j].a, near[j].b, near[j].c, near[j].n) >= near[j].need2)
            j++;
        if (j == near_count)
            break;
    }
    return fmax(0, t);
}

/* Last camera updates for the debug command: ray length, hard wall limit and
 * the distance shown, in game units (tuning the smoothing needs the sequence). */
typedef struct {
    uint32_t run;
    int len, limit, shown, ahead, pred[PACE_STEPS], pace, pivot[3], eye[3];
} Trace;
static Trace trace[16];
/* Debug snapshot of one update's faces, pivot and eye ('s' requests, 'f' reads). */
static WallFace snap_faces[ACTOR_FACES + SCENE_FACES];
static unsigned snap_count, snap_actor;
static Vec snap_pivot, snap_eye;
static volatile int snap_request;
/* Nearest distance from the pivot along the ray at which the followed model is still drawn (see KEEP_DRAWN_SZ), or 0
 * when the game's own eye (the whole ray) already leaves it undrawn. The view axis is the camera matrix's third column
 * (halfwords 2, 5, 8; the first two columns carry the projection scale): with the AIRBASE values it gives the origin's
 * SZ within one unit of the game's depth value at 48, 60 and 73 units. sz_game: the origin's SZ at the game's eye
 * (the largest of the guesses below).
 * The origin read here is one frame old: the game moves the model after this hook and draws it where it moved to
 * (frame-end RAM gives the game's depth value exactly; the origin read here does not). Carrying it on by its last
 * step is not enough either: AIRBASEX, backing into the wall at 9-17 units per frame, the old origin put the depth
 * 8-12 units too deep (Lian still vanished for 17 frames of a sweep); DISCO, stopping at a wall (step 9 -> 2 -> 0),
 * the carried origin put it 7-10 units too near, the original was taken for hidden and Lian vanished. So the origin
 * is taken anywhere within two steps of where it is now, either way (standing against a wall the origin also shuffles
 * a few units back and forth: SLUMS2): the original counts as drawn if any of these shows it (when unsure the game's
 * own camera is kept, which draws exactly what the original draws), and the view stays out far enough for all of
 * them. With a shuffling origin that distance alternated 50, 59, 50, 56 from update to update, an in-out flicker
 * with Smooth Motion; so it comes back in by at most KEEP_EASE per update (going out is at once). */
#define KEEP_EASE 8.0
static Vec root_prev;
static uint32_t root_prev_run;
static double keep_a, keep_b; /* debug: origin SZ at the shown distance is keep_a - shown / len * keep_b (nearest) */
static double keep_da, keep_s; /* debug: the bracket half-width and this update's origin step along the view axis */
static double keep_need;      /* the origin SZ kept this update: KEEP_SOLID_SZ, KEEP_DRAWN_SZ or 0 (none) */
static double keep_drawn_dist(uint32_t camera, uint32_t model, Vec ray, double len, double* sz_game) {
    *sz_game = -1;
    keep_need = 0;
    if (!ram(model, 0x20))
        return 0;
    Vec axis = {(int16_t)psx_mod_read_half(camera + 4), (int16_t)psx_mod_read_half(camera + 10),
                (int16_t)psx_mod_read_half(camera + 16)};
    const double n2 = dot(axis, axis);
    if (n2 < 1000.0 * 1000.0)
        return 0;
    axis = scale(axis, 1 / sqrt(n2));
    const Vec root = read_pos(model + 0x14);
    Vec step = sub(root, root_prev);
    const int consecutive = root_prev_run + 1 == runs;
    if (!consecutive || dot(step, step) > 64.0 * 64.0) /* first update, or a jump (cut, load) */
        step = (Vec){0, 0, 0};
    root_prev = root, root_prev_run = runs;
    /* a = the origin's depth in front of the pivot, within two steps either way; SZ at pivot + f * ray is a - f * b,
     * b < 0 (the eye is behind the pivot). */
    /* The larger of the last two steps: SLUMS2, against a wall, the origin moved on every other update only (steps
     * 0, X, 0, X), so the distance needed still alternated by 3-8 units. */
    static double last_da;
    const double da_now = 2 * fabs(dot(axis, step)), da = fmax(da_now, consecutive ? last_da : 0);
    last_da = da_now;
    const double a0 = dot(axis, sub(root, follow_pivot)), b = dot(axis, ray);
    keep_a = a0 - da, keep_b = b, keep_da = da, keep_s = dot(axis, step);
    *sz_game = a0 + da - b;
    static double last_keep;
    double keep = 0;
    /* The line the original keeps the player above: solid when any guess of the game's eye draws her solid, else
     * drawn when any guess draws her. */
    keep_need = !keep_drawn || b >= -1 ? 0
                : keep_solid && *sz_game >= SOLID_SZ ? KEEP_SOLID_SZ
                : *sz_game >= HIDE_SZ ? KEEP_DRAWN_SZ : 0;
    if (keep_need > 0)
        keep = fmin(len, len * (a0 - da - keep_need) / b);
    if (consecutive && last_keep > 0)
        keep = fmax(keep, fmin(len, last_keep - KEEP_EASE));
    return last_keep = fmax(0, keep);
}
/* debug 'd': [run, origin SZ at the game's eye, keep distance, shown, origin SZ there, clear distance along the ray
 * (wall limit), shown without the keep rule, origin SZ kept, and x10: the origin's depth in front of the pivot (a0),
 * the ray along the view axis (b), this update's origin step along it, the bracket half-width (da)] */
static int keep_ring[16][12];
static void apply_camera(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    /* The camera shake pass has now finished writing the render-space eye.
     * Match the primary view chain used by 80031B18 and its unparented node. */
    if (!enabled || !follow_model)
        return;
    const uint32_t camera = cpu->gpr[4];
    uint32_t view = psx_mod_read_word(cpu->gpr[28] + VIEWS_GP);
    if (!ram(camera, 0x24) || !ram(view, 4))
        return;
    uint32_t ref = psx_mod_read_word(view);
    if (!ram(ref, 4) || psx_mod_read_word(ref) != camera || psx_mod_read_word(camera + 0x20))
        return;
    uint32_t model = follow_model;
    follow_model = 0;
    if (model != psx_mod_read_word(FOLLOW)) {
        fraction = 1;
        shown = -1;
        return;
    }
    Vec eye = read_pos(camera + 0x14);
    Vec ray = sub(eye, follow_pivot);
    double len2 = dot(ray, ray);
    if (len2 < 32 * 32 || len2 > 1800 * 1800) {
        fraction = 1;
        shown = -1;
        box_valid = 0;
        return;
    }
    /* Region the renderer gathers faces from for the next update. A jump of the
     * pivot (savestate, level change, cutscene cut) drops the cached faces. */
    static Vec last_pivot;
    if (clear_request ||
        (box_valid && dot(sub(follow_pivot, last_pivot), sub(follow_pivot, last_pivot)) > 1500.0 * 1500.0)) {
        cache_clear();
        clear_request = 0;
    }
    last_pivot = follow_pivot;
    updates++;
    const double reach = REACH;
    box_lo = (Vec){fmin(follow_pivot.x, eye.x) - reach, fmin(follow_pivot.y, eye.y) - reach,
                   fmin(follow_pivot.z, eye.z) - reach};
    box_hi = (Vec){fmax(follow_pivot.x, eye.x) + reach, fmax(follow_pivot.y, eye.y) + reach,
                   fmax(follow_pivot.z, eye.z) + reach};
    box_valid = 1;
    const double len = sqrt(len2);
    const double limit = clear_limit(follow_pivot, ray);
    /* Where the view will be in LOOKAHEAD updates if it keeps moving: start
     * easing in now when a wall is coming, instead of jumping at it later. */
    static Vec prev_pivot, prev_eye;
    static int have_prev;
    double ahead = len, ahead_hit = 9999; /* ahead_hit: only when the predicted ray really meets a wall */
    double pred[PACE_STEPS + 1]; /* pacing: the wall limit predicted k updates ahead (9999: none) */
    for (int k = 0; k <= PACE_STEPS; k++)
        pred[k] = 9999;
    Vec p2 = follow_pivot, r2 = ray;
    int have_ahead = 0;
    /* shown < 0: the view was reset (load, cut, no camera for a while): the previous pivot and eye are stale,
     * so no prediction this update. */
    if (have_prev && shown >= 0 && dot(sub(follow_pivot, prev_pivot), sub(follow_pivot, prev_pivot)) < 200.0 * 200.0) {
        const double steps = smoothing ? LOOKAHEAD2 : LOOKAHEAD;
        p2 = add(follow_pivot, scale(sub(follow_pivot, prev_pivot), steps));
        const Vec e2 = add(eye, scale(sub(eye, prev_eye), steps));
        r2 = sub(e2, p2);
        have_ahead = 1;
        const double f = clear_limit(p2, r2);
        ahead = f * sqrt(dot(r2, r2));
        if (f > 0.1 && f < 1 && ahead >= min_dist) /* near 0: the predicted pivot is inside scenery, not a wall behind it */
            ahead_hit = ahead;
        if (pace_rate > 0)
            for (int k = 1; k <= PACE_STEPS; k++) {
                if (smoothing && k == (int)LOOKAHEAD2) {
                    pred[k] = ahead_hit;
                    continue;
                }
                const Vec pk = add(follow_pivot, scale(sub(follow_pivot, prev_pivot), k));
                const Vec rk = sub(add(eye, scale(sub(eye, prev_eye), k)), pk);
                const double fk = clear_limit(pk, rk);
                if (fk > 0.1 && fk < 1 && fk * sqrt(dot(rk, rk)) >= min_dist) /* as ahead_hit; and see unclearable below */
                    pred[k] = fk * sqrt(dot(rk, rk));
            }
    } else {
        plan_count = plan_misses = 0; /* the view jumped (or this is the first update): old predictions mean nothing */
    }
    prev_pivot = follow_pivot, prev_eye = eye, have_prev = 1;
    if (snap_request) {
        memcpy(snap_faces, faces, sizeof faces);
        snap_count = face_count;
        snap_actor = actor_face_count;
        snap_pivot = follow_pivot;
        snap_eye = eye;
        snap_request = 0;
    }
    runs++;
    if (limit < 1)
        hits++;
    /* Distances in world units: the ray length changes as the game's own
     * camera moves, so a fraction would make the shown distance jump. */
    static double prev_len = -1;
    const double grow = prev_len < 0 ? 0 : len - prev_len; /* the game camera's own move this update */
    /* Last update showed the game's own distance (nothing pulled it in). */
    const int following = prev_len < 0 || shown < 0 || shown >= prev_len - 0.5;
    prev_len = len;
    /* SF2: a wall nearer the pivot than min_dist cannot be cleared: the camera would have to be inside the player's
     * head to be in front of it, and at min_dist it is still behind it. AIRBASEX, walking past a tree: the trunk
     * crossed the ray 0-14 units from the pivot, the view snapped 318 -> 48 in one update and the trunk still filled
     * the screen (sweep e3, 2026-12-12). Backing into a wall is the same. Such a wall only sets the min_dist floor
     * as the target and the view eases there (no hard clamp; it is behind that wall either way). Ignoring it instead
     * (keeping the game's camera) made in-out-in flicker where the game's camera swings out from a wall behind the
     * player: the wall became clearable at ~49 and pulled the view back in from 73 (AIRBASE, TRAIN, GULAG2, e4). The
     * predictions above skip such walls. */
    const int unclearable = min_dist > 0 && limit * len < min_dist;
    const double wall = unclearable ? fmin(len, min_dist) : limit * len;
    double target;
    const double before = shown;
    if (smoothing == 0) {
        /* Anticipation pulls in at most halfway: a predicted wall that never comes
         * must not park the camera at the player's head. */
        target = fmin(wall, fmax(ahead, 0.5 * wall));
        if (shown < 0)
            shown = len;
        if (target < shown)
            shown = fmax(target, shown - EASE_IN);
        else if (++settle > SETTLE_UPDATES)
            shown = fmin(target, shown + EASE_OUT);
        if (target < shown + 1)
            settle = 0;
    } else {
        /* The game's own camera pumps in and out by itself (turning in a
         * corridor swings it between ~350 and ~140 units every ~2 s); moving
         * against that, or standing still while it moves, is what reads as the
         * walls wobbling. So: anticipate a wall only when the predicted view
         * really meets one (the predicted ray length alone jitters with the
         * walk bob) and the game camera is not pulling back out, never hold
         * while it does, and when going back out move at least as fast as it
         * does, plus a catch-up. */
        target = wall;
        /* The look-ahead wall is also pacing's plan 4 updates ahead (pred[LOOKAHEAD2]), which moves in by even
         * steps that reach it when it is due. Easing towards it here at EASE_IN2 per update reached it about four
         * updates early and then sat there, nearer than any wall: Tokyo slot 8 turning left, 337 -> 119 while the
         * wall was still 238 out and came at 97-100 four updates later; Kabul/Tokyo turns showed the same slow
         * early pull-in with no wall near. So with pacing on, a predicted wall is pacing's job alone; without
         * pacing (p0) the look-ahead still eases in as before. */
        if (pace_rate <= 0 && ahead_hit < wall && grow < OUT_RATE)
            target = fmin(wall, fmax(ahead_hit, 0.5 * wall));
        if (shown < 0)
            shown = len;
        if (target < shown) {
            shown = fmax(target, shown - EASE_IN2);
            settle = 0;
        } else if (following) {
            /* Nothing was in the way: keep showing the game's camera as it is.
             * Holding here turned its walk bob (a few units out per update)
             * into a zoom stutter in step with the walk, most visible on the
             * floor. The hold below is only for coming back out from a wall. */
            shown = target;
        } else {
            if (grow > OUT_RATE)
                settle = SETTLE_UPDATES;
            if (++settle > SETTLE_UPDATES)
                shown = fmin(target, shown + fmax(EASE_OUT, grow + EASE_OUT / 2));
            if (target < shown + 1)
                settle = 0;
        }
    }
    if (!unclearable)
        shown = fmin(shown, wall); /* never behind a wall */
    if (steady && before >= 0 && fabs(len - before) < 400) {
        /* Steady: follow the game's distance at a limited rate both ways, so its pumping (in towards a corridor
         * wall as it swings, back out right after) becomes a slow drift. The view may then stay further out
         * than the game's camera, but only as far as the extended ray is clear, and a wall that our faces
         * show still pulls it in at once. */
        /* After a wall pulls the view in, hold that distance for STEADY_HOLD updates, then ramp the way back out
         * up to STEADY_OUT: turning in a corridor pulls in about every 1-2 s, so the view sits at a near steady
         * distance instead of pumping. Only a wall counts as a pull, not the game moving its own camera. */
        static uint32_t since_pull = 9999;
        const double out = since_pull < STEADY_HOLD ? 0 : fmin(STEADY_OUT, 0.5 * (since_pull - STEADY_HOLD + 1));
        double want = len < before ? fmax(len, before - STEADY_IN) : fmin(len, before + out);
        if (want > len) { /* the extended ray; an unclearable wall (see wall above) eases to min_dist */
            const double clear = want * clear_limit(follow_pivot, scale(ray, want / len));
            want = min_dist > 0 && clear < min_dist ? fmax(min_dist, fmin(len, before) - EASE_IN2) : clear;
        } else
            want = unclearable ? fmin(want, fmax(wall, before - EASE_IN2)) : fmin(want, wall);
        if (have_ahead) {
            /* A wall the view will meet within STEADY_AHEAD updates (twice the smoothing's look-ahead): start
             * moving in now at STEADY_EASE per update, so turning into a corridor wall is a gentle dolly, not a
             * lurch. A wall that comes faster still clamps at once above. Only the boom's swing is predicted,
             * from where the player is now: walking, the player's own predicted path ran into scenery and
             * dipped the view 60 units for nothing. */
            const Vec r8 = add(ray, scale(sub(r2, ray), STEADY_AHEAD / LOOKAHEAD2));
            const double l8 = sqrt(dot(r8, r8));
            if (l8 > 32) {
                const double f = clear_limit(follow_pivot, scale(r8, fmax(want, before) / l8));
                if (f > 0.1 && f < 1 && f * fmax(want, before) >= min_dist)
                    want = fmin(want, fmax(fmax(f * fmax(want, before), 0.5 * want), before - STEADY_EASE));
            }
        }
        shown = want;
        since_pull = len - wall > 8 ? 0 : since_pull + 1; /* a wall limits the view (not the game moving it) */
    }
    double pace = 9999; /* debug: the bound pacing put on the view this update */
    if (pace_rate > 0 && before >= 0) {
        unsigned n = 0;
        /* Forget a plan PACE_MEMORY updates past its due update, or when this update predicts a wall for the
         * same update (a miss keeps it): stale walls held the view in while a corridor wall receded (Tokyo). */
        for (unsigned i = 0; i < plan_count; i++) {
            const uint32_t k = plans[i].due - updates;
            if (updates < plans[i].due + PACE_MEMORY && !(plans[i].due > updates && k <= PACE_STEPS && pred[k] < 9999))
                plans[n++] = plans[i];
        }
        plan_count = n;
        int nearer = 0; /* this update predicts a wall nearer than the view */
        for (int k = 1; k <= PACE_STEPS; k++)
            nearer |= pred[k] < before;
        plan_misses = nearer ? 0 : plan_misses + 1;
        if (plan_misses >= PACE_MISSES)
            plan_count = 0;
        for (int k = 1; k <= PACE_STEPS && plan_count < PACE_PLANS; k++)
            if (pred[k] < 9999)
                plans[plan_count].wall = pred[k], plans[plan_count++].due = updates + (uint32_t)k;
        double bound = 1e9, step = 0;
        for (unsigned i = 0; i < plan_count; i++) {
            if (plans[i].wall >= before)
                continue;
            const double m = plans[i].due > updates ? plans[i].due - updates : 1; /* updates left to reach it */
            bound = fmin(bound, plans[i].wall + m * pace_rate);
            step = fmax(step, (before - plans[i].wall) / (m + 1)); /* even steps: now and the m to come */
        }
        pace = fmax(bound, before - step);
        /* A predicted wall that never comes must not park the view at the player's head: pacing pulls in at most
         * to half the wall limit of this update (the anticipation's own floor). Tokyo hotel corridor, turning at
         * the painting wall: predictions of 49-83 pulled the view 343 -> 130 while the wall stayed 330+ out. */
        pace = fmax(pace, 0.5 * wall);
        /* And not against the game's own camera: while it moves out (more than its walk bob), pacing holds the
         * view instead of pulling it in for a predicted wall. Moving out and then in on the next update is the
         * pull-away flicker with Smooth Motion (men's room turning right: 236 -> 251 out with the game, then 218,
         * 178 in while the game's eye kept going out to 267). A wall that really limits the ray still clamps at
         * once above, so this never puts the view behind a wall. */
        if (grow > OUT_RATE && pace < before)
            pace = before;
        shown = fmin(shown, pace);
    } else
        plan_count = plan_misses = 0;
    /* Never back out while the game's own camera is moving in. Pacing pulls the view in for a predicted wall; when
     * the predictions lapse the view eases out (EASE_OUT per update), and the next prediction pulls it in again:
     * turning at the Tokyo hotel corridor's painting wall the view went 343 -> 130 (paced), 154, 178 (easing out
     * while the game's eye came in 312 -> 257), then 138, 115, 69 as the wall really arrived. With Smooth Motion
     * that in-out-in over three game frames reads as the wall flickering towards and away from the camera (user
     * recording, 2026-12-07). Holding is always safe: the view stays nearer than a position that was within every
     * limit above, and it follows the game's eye in once that comes nearer. The walk bob (+-5) does not count. */
    if (before >= 0 && shown > before && grow < -OUT_RATE)
        shown = before;
    if (min_dist > 0)
        shown = fmax(shown, fmin(len, min_dist));
    double sz_game;
    const double keep = keep_drawn_dist(camera, model, ray, len, &sz_game), unkept = shown;
    shown = fmax(shown, keep); /* the player stays drawn (solid) where the game's own camera draws her so */
    int* kr = keep_ring[(runs - 1) & 15];
    kr[0] = (int)(runs - 1), kr[1] = (int)lround(sz_game), kr[2] = (int)lround(keep), kr[3] = (int)lround(shown);
    kr[4] = sz_game < 0 ? -1 : (int)lround(keep_a - shown / len * keep_b);
    kr[5] = (int)lround(limit * len), kr[6] = (int)lround(unkept), kr[7] = (int)keep_need;
    kr[8] = (int)lround(10 * (keep_a + keep_da)), kr[9] = (int)lround(10 * keep_b), kr[10] = (int)lround(10 * keep_s);
    kr[11] = (int)lround(10 * keep_da);
    fraction = steady ? shown / len : fmin(1, shown / len);
    trace[(runs - 1) & 15] = (Trace){runs - 1, (int)len, (int)wall, (int)shown, (int)fmin(smoothing ? ahead_hit : ahead, 9999),
                                     {(int)pred[1], (int)pred[2], (int)pred[3], (int)pred[4], (int)pred[5], (int)pred[6]},
                                     (int)fmin(pace, 9999),
                                     {(int)follow_pivot.x, (int)follow_pivot.y, (int)follow_pivot.z}, {(int)eye.x, (int)eye.y, (int)eye.z}};
    if (fabs(fraction - 1) < 1e-4 || enabled == 2) /* 2 = measure only (debug command) */
        return;
    Vec corrected = add(follow_pivot, scale(ray, fraction));
    psx_mod_write_word(camera + 0x14, (uint32_t)(int32_t)lround(corrected.x));
    psx_mod_write_word(camera + 0x18, (uint32_t)(int32_t)lround(corrected.y));
    psx_mod_write_word(camera + 0x1c, (uint32_t)(int32_t)lround(corrected.z));
}
static int command(const char* args, char* reply, int cap) {
    if (args && args[0] == 'y') { /* last view yaws, oldest first, 0.01 degree */
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t i = yaw_count > 64 ? yaw_count - 64 : 0; i < yaw_count && n < cap; i++)
            n += snprintf(reply + n, (size_t)(cap - n), "%s%d", n > 1 ? "," : "", yaw_ring[i & 63]);
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] == 'a') { /* actors seen at the collision call since activation */
        int n = snprintf(reply, (size_t)cap, "[");
        for (unsigned i = 0; i < seen_count && n < cap; i++)
            n += snprintf(reply + n, (size_t)(cap - n), "%s%u", i ? "," : "", seen_actors[i]);
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    /* d0/d1/d2: keep the player off / drawn / drawn and solid where the original draws her so; d: last updates
     * (see keep_ring) */
    if (args && args[0] == 'd') {
        if (args[1] >= '0' && args[1] <= '2') {
            keep_drawn = args[1] != '0';
            keep_solid = args[1] == '2';
            return snprintf(reply, (size_t)cap, "{\"keep_drawn\":%d,\"keep_solid\":%d}", keep_drawn, keep_solid);
        }
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t r = runs > 12 ? runs - 12 : 0; r < runs && n < cap; r++) {
            const int* k = keep_ring[r & 15];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", n > 1 ? "," : "", k[0],
                          k[1], k[2], k[3], k[4], k[5], k[6], k[7], k[8], k[9], k[10], k[11]);
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] == 'k' && args[1] >= '0' && args[1] <= '9') { /* nearest camera distance to the pivot, 0 = off */
        min_dist = atof(args + 1);
        return snprintf(reply, (size_t)cap, "{\"min\":%g}", min_dist);
    }
    if (args && args[0] == 't' && (args[1] == '0' || args[1] == '1')) { /* steady camera off / on */
        steady = args[1] == '1';
        return snprintf(reply, (size_t)cap, "{\"steady\":%d}", steady);
    }
    if (args && (args[0] == 'o' || args[0] == 'n')) { /* smoothing: o = first easing, n = follows the game */
        smoothing = args[0] == 'n';
        return snprintf(reply, (size_t)cap, "{\"smoothing\":%d}", smoothing);
    }
    if (args && args[0] == 'p' && args[1] >= '0' && args[1] <= '9') { /* pacing step threshold, units (0 = off) */
        pace_rate = atof(args + 1);
        return snprintf(reply, (size_t)cap, "{\"pace\":%g}", pace_rate);
    }
    if (args && args[0] == 'v') { /* last updates: [run, pivot xyz, game eye xyz] */
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t r = runs > 12 ? runs - 12 : 0; r < runs && n < cap; r++) {
            const Trace* t = &trace[r & 15];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[%u,%d,%d,%d,%d,%d,%d]", n > 1 ? "," : "", t->run, t->pivot[0],
                          t->pivot[1], t->pivot[2], t->eye[0], t->eye[1], t->eye[2]);
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] == 'l') { /* last updates: [run, len, limit, shown, ahead, pace bound, predicted 1..6] */
        int n = snprintf(reply, (size_t)cap, "[");
        for (uint32_t r = runs > 12 ? runs - 12 : 0; r < runs && n < cap; r++) {
            const Trace* t = &trace[r & 15];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[%u,%d,%d,%d,%d,%d", n > 1 ? "," : "", t->run, t->len,
                          t->limit, t->shown, t->ahead, t->pace);
            for (int k = 0; k < PACE_STEPS && n < cap; k++)
                n += snprintf(reply + n, (size_t)(cap - n), ",%d", t->pred[k]);
            if (n < cap)
                n += snprintf(reply + n, (size_t)(cap - n), "]");
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]");
        return n;
    }
    if (args && args[0] >= '0' && args[0] <= '2') {
        enabled = args[0] - '0';
        clear_request = 1; /* the cache belongs to the emulation thread */
        fraction = 1;
        shown = -1;
        follow_node = 0;
        follow_model = 0;
    }
    if (args && args[0] == 'm') { /* camera matrix row lengths and orthogonality (4096 = unit) */
        double n[3], o;
        for (int i = 0; i < 3; i++)
            n[i] = sqrt(cam_r[3 * i] * cam_r[3 * i] + cam_r[3 * i + 1] * cam_r[3 * i + 1] + cam_r[3 * i + 2] * cam_r[3 * i + 2]);
        o = (cam_r[0] * cam_r[3] + cam_r[1] * cam_r[4] + cam_r[2] * cam_r[5]) / 4096;
        return snprintf(reply, (size_t)cap, "[%.1f,%.1f,%.1f,%.1f]", n[0], n[1], n[2], o);
    }
    if (args && args[0] == 's') {
        snap_request = 1;
        return snprintf(reply, (size_t)cap, "ok");
    }
    if (args && args[0] == 'f') { /* faces of the last update: index ARG.. as x,y,z lists */
        unsigned i = (unsigned)atoi(args + 1);
        int n = snprintf(reply, (size_t)cap, "{\"count\":%u,\"actor\":%u,\"pivot\":[%d,%d,%d],\"eye\":[%d,%d,%d],\"f\":[",
                         snap_count, snap_actor, (int)snap_pivot.x, (int)snap_pivot.y, (int)snap_pivot.z,
                         (int)snap_eye.x, (int)snap_eye.y, (int)snap_eye.z);
        for (unsigned k = 0; k < 6 && i + k < snap_count && n < cap; k++) {
            const WallFace* w = &snap_faces[i + k];
            n += snprintf(reply + n, (size_t)(cap - n), "%s[", k ? "," : "");
            for (unsigned j = 0; j < w->count && n < cap; j++)
                n += snprintf(reply + n, (size_t)(cap - n), "%s%d,%d,%d", j ? "," : "", (int)w->vertices[j].x,
                              (int)w->vertices[j].y, (int)w->vertices[j].z);
            if (n < cap)
                n += snprintf(reply + n, (size_t)(cap - n), "]");
        }
        if (n < cap)
            n += snprintf(reply + n, (size_t)(cap - n), "]}");
        return n;
    }
    return snprintf(reply, (size_t)cap, "{\"enabled\":%d,\"steady\":%d,\"frac\":%d,\"runs\":%u,\"hits\":%u,\"faces\":%u,\"objects\":%u,"
                    "\"world\":%u,\"bad\":%u,\"actor_faces\":%u}",
                    enabled, steady, (int)lround(4096 * fraction), runs, hits, face_count, object_faces, world_faces,
                    bad_records, actor_face_count);
}
static void read_steady(void) {
    char v[32];
    steady = psx_mod_current_option_value("camera", v, sizeof v) && !strcmp(v, "steady");
    const char* e = getenv("SF2_STEADY_CAMERA"); /* 1 / 0 overrides the launcher for a test run */
    if (e && *e)
        steady = e[0] != '0';
}
static int option_changed(const char* option_id, const char* value) {
    (void)option_id;
    (void)value;
    read_steady();
    return 1;
}
static void activate(void) {
    const char* e = getenv("SF2_CAMERA_COLLISION");
    enabled = !e || e[0] != '0'; /* on by default; SF2_CAMERA_COLLISION=0 = original camera */
    e = getenv("SF2_CAMERA_SMOOTHING");
    smoothing = !e || e[0] != '0'; /* SF2_CAMERA_SMOOTHING=0 = the first easing (A/B) */
    e = getenv("SF2_CAMERA_MIN"); /* nearest camera distance to the pivot in units, 0 = none (SF3 behaviour) */
    if (e && *e)
        min_dist = atof(e);
    e = getenv("SF2_CAMERA_KEEP_PLAYER"); /* 0 = the view may hide the player (A/B; see KEEP_DRAWN_SZ) */
    keep_drawn = !e || e[0] != '0';
    e = getenv("SF2_CAMERA_KEEP_SOLID"); /* 0 = the view may turn the player see-through (A/B; see KEEP_SOLID_SZ) */
    keep_solid = !e || e[0] != '0';
    e = getenv("SF2_CAMERA_PACE"); /* step threshold in units, 0 = no pacing (A/B) */
    if (e && *e)
        pace_rate = atof(e);
    read_steady();
    cache_clear();
    fraction = 1;
    shown = -1;
    follow_node = 0;
}
PSX_MOD_CONSTRUCTOR(sf2_register_camera_collision) {
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_option_changed_plugin(ID, option_changed);
    (void)psx_mod_register_instruction_plugin(ID, 0x8008F0D4u, 0x0C02D70Cu, record_actor);  /* SF3 0x80091918 */
    (void)psx_mod_register_instruction_plugin(ID, 0x8003109Cu, 0x0C009352u, collect_faces); /* SF3 0x80031B64 */
    (void)psx_mod_register_instruction_plugin(ID, 0x8001E60Cu, 0x05600077u, render_face);   /* SF3 0x8001ED80 */
    (void)psx_mod_register_instruction_plugin(ID, 0x800188E0u, 0x27BDFF94u, object_begin);  /* SF3 0x80018D28 */
    (void)psx_mod_register_instruction_plugin(ID, 0x80018BA0u, 0x31E10020u, object_face);   /* SF3 0x80018FE8 */
    (void)psx_mod_register_instruction_plugin(ID, 0x80034CA4u, 0x8FBF0020u, apply_camera);  /* SF3 0x800357C4 */
    (void)psx_mod_register_command("sf2_camera", command);
}
