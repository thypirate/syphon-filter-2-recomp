/* Syphon Filter 2: characters drawn with the same sub-pixel geometry correction as the world, without holes.
 *
 * Port of Syphon Filter 3's sf3_character_geometry.c (same Eidetic engine). Every site was found in SF2 by instruction
 * pattern (analysis/research/render/report.md, local) and each hook is registered on its exact instruction word.
 * The character renderers A (0x8001ADA4) and its Gouraud twin B (0x8001B63C) transform each rigid body part, then
 * build triangles from the transformed vertices and cull back faces with NCLIP on the integer screen positions
 * (0x8001B124, 0x8001B8E4). Under geometry correction a thin triangle that is edge-on on the PS1 grid can face the
 * camera at its exact position: the game culls it, its neighbours are drawn at their exact positions, and a ~1 px
 * hole opens (slivers at cheeks, ears and collars; face plates that do not stick to the head). The fix is precise
 * culling (NCLIP on the exact positions), which this package requests from the runtime at activation, plus the
 * PGXP vertex weld; with them characters stay fully corrected ("corrected", the default). SF3 verified it on the
 * Tokyo bellhop close-up (2026-12-03); the owner saw the same face problem in SF2's PGXP build (2026-12-10).
 *
 * The other modes act on every vertex the character renderers store into a packet (swc2 SXY0..2), right after
 * each store, in the same five packet layouts as SF3 (hook PC = the instruction after the swc2):
 *   A: 0x8001B218/B224/B230 -> s4+0x08/0x14/0x20      0x8001B2C8/B2D0/B2D8 -> s4+0x08/0x10/0x18
 *      0x8001B324 (flat)    -> s4+0x08/0x0C/0x10
 *   B: 0x8001B99C/B9A4/B9AC -> s4+0x08/0x10/0x18      0x8001BA54 (flat)    -> s4+0x08/0x0C/0x10
 * "original" snaps each one back onto the PS1 pixel while keeping its GTE depth (exact PS1 shape, perspective-
 * correct textures); "anchored" and "smooth" are experimental variants (below).
 * The launcher's Mods > Character Geometry > "mode" option picks corrected / original / anchored / smooth; its
 * "weld" option switches the PGXP vertex weld (gpu.h). Both can change on a running game. For test runs
 * SF2_CHAR_GEOMETRY (corrected / original / anchor / smooth) and SF2_CHAR_PGXP=1 (corrected) override the mode,
 * SF2_CHAR_EXPAND the smooth growth, SF2_CHAR_DEPTH=0/1 the character depth test, PSX_PGXP_WELD the weld and
 * PSX_PGXP_CULLING the culling. Inert without geometry correction.
 *
 * The code is shared by SF1, SF2 and SF3: port-common/sf-engine/sf_character_geometry.c. This file holds SF2's
 * values: hook sites, registers, packet offsets and names. */
#include "mod_plugins.h"
#include "sf_character_geometry.h"

/* Objects carried by a character (a held gun) are not part of its model: the object renderer (SF2 0x800188E0, SF3 0x80018D28) draws
 * them (instance in the caller's $s4, its +0x18 = the character it is attached to, 0 for a free object; the object
 * loop (SF3 0x800119C8) gives such objects their own distance limit). With the depth test on, their triangles (one
 * RTPT each, SXY stored to s3+8/+0x14/+0x20, all stored by 0x80018BA0 in SF2, 0x80018FE8 in SF3) are marked too, so the gun sorts against the
 * body holding it. Free objects (crates, doors, pickups) keep the PS1 order. SF2's object renderer is SF3's
 * byte for byte at -0x448 (I: the +0x18 holder field is the same). Observed in SF3 2026-12-05 (fntrace, Kabul and
 * Mine savestates): Lian's pistol and each henchman's gun are built here after all characters, with the owner's
 * ordering table (same a2 as the owner's FUN_800199d0 call); a pistol is 10 triangles whose 30 vertices all carry
 * GTE depth and get marked. In the GPU's draw order (pgxp_tri_ring, Australia scientist, 2026-12-06) the gun's
 * triangles land interleaved with the body's, i.e. sorted per triangle like the body, not as one unit. Without the
 * marks the character-only test could not sort a gun against the body holding it. */
static const sf_character_geometry_site k_sites[] = {
    {0x8001ADA4u, 0x27BDFFB0u, SF_CG_ANCHOR, 0}, /* draw entry A */
    {0x8001B63Cu, 0x27BDFFB0u, SF_CG_ANCHOR, 0}, /* draw entry B */
    {0x8001B218u, 0xAE88000Cu, SF_CG_VERTEX, 0}, /* sw $t0,0xc($s4)  */
    {0x8001B224u, 0xAE890018u, SF_CG_VERTEX, 1}, /* sw $t1,0x18($s4) */
    {0x8001B230u, 0xA68A0024u, SF_CG_VERTEX, 2}, /* sh $t2,0x24($s4) */
    {0x8001B2C8u, 0xAE88000Cu, SF_CG_VERTEX, 3}, /* sw $t0,0xc($s4)  */
    {0x8001B2D0u, 0xAE890014u, SF_CG_VERTEX, 4}, /* sw $t1,0x14($s4) */
    {0x8001B2D8u, 0xA68A001Cu, SF_CG_VERTEX, 5}, /* sh $t2,0x1c($s4) */
    {0x8001B324u, 0xAE980014u, SF_CG_FLAT, 0}, /* sw $t8,0x14($s4) */
    {0x8001B99Cu, 0xAE88000Cu, SF_CG_VERTEX, 3}, /* sw $t0,0xc($s4)  */
    {0x8001B9A4u, 0xAE890014u, SF_CG_VERTEX, 4}, /* sw $t1,0x14($s4) */
    {0x8001B9ACu, 0xA68A001Cu, SF_CG_VERTEX, 5}, /* sh $t2,0x1c($s4) */
    {0x8001BA54u, 0xAE980014u, SF_CG_FLAT, 0}, /* sw $t8,0x14($s4) */
    {0x800188E0u, 0x27BDFF94u, SF_CG_OBJECT_ENTRY, 0}, /* object renderer entry */
    {0x80018BA0u, 0x31E10020u, SF_CG_OBJECT_TRI, 0}, /* andi $at,$t7,0x20 */
};

static const sf_character_geometry_config k_sf2_character_geometry = {
    .id = "sf2.character-geometry",
    .command = "sf2_char",
    .log_tag = "sf2",
    .package_text = "sf2.enhancement.character-geometry 1.0",
    .env_pgxp = "SF2_CHAR_PGXP",
    .env_geometry = "SF2_CHAR_GEOMETRY",
    .env_expand = "SF2_CHAR_EXPAND",
    .env_depth = "SF2_CHAR_DEPTH",
    .weld_default_on = 1,
    .packet_reg = 20,                                   /* $s4: the packet being built */
    .vertex_offsets = {0x08, 0x14, 0x20, 0x08, 0x10, 0x18}, /* A layout, then B layout (s4+...) */
    .flat_offsets = {0x08, 0x0C, 0x10},                 /* flat layout */
    .object_instance_reg = 20,                           /* $s4 */
    .object_holder_offset = 0x18,                       /* instance +0x18: the character holding it */
    .object_packet_reg = 19,                            /* $s3 */
    .object_vertex_offsets = {0x08, 0x14, 0x20},
    .sites = k_sites,
    .site_count = sizeof k_sites / sizeof k_sites[0],
};

PSX_MOD_CONSTRUCTOR(sf2_register_character_geometry) { sf_character_geometry_register(&k_sf2_character_geometry); }
