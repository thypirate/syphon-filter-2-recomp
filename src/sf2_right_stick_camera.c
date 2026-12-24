/* Syphon Filter 2: optional right-stick orbit camera (port of Syphon Filter 3's sf3_right_stick_camera.c, with its
 * Smooth Motion handoff counter).
 *
 * The right stick swings the follow camera round Gabe; releasing it eases back to the stock view. The stock analog
 * control reads both right-stick axes for movement, so the default (Original controls) leaves the game untouched;
 * SF2_RIGHT_STICK_CAMERA=1 / 0 overrides the launcher option for a test run.
 *
 * Every site was found in SF2 by instruction pattern (syphon-filter-engine find_sites.py right_stick_a/_b, the pad
 * decoder by its byte copies), compared with SF3's code side by side, and is registered on its exact SF2 word. The
 * camera update (SF2 0x80035614, SF3 0x80036134) and the profile eye reader (0x80031464, SF3 0x80031F2C) are the
 * same instructions in both games; the camera block, follow object and pad buffers moved.
 *   0x80021930 jal 0x800F5888 (0C03D622)  SF3 0x800220D4  pad decoder (0x80021898): $s0+6/+7 hold the copied RX/RY
 *                                          that the movement code reads at 0x80021F3C / 0x80021F5C.
 *   0x800356A0 jal 0x80025130 (0C00944C)  SF3 0x800361C0  camera update: fresh eye at a2 = sp+0x10, s2 = controller,
 *                                          s1 = camera.
 *   0x800356C8 jal 0x800253C0 (0C0094F0)  SF3 0x800361E8  camera update: view direction at a2 = s0 = sp+0x20.
 *                                          The shake pass after it ends in camera collision's wall test (0x80034CA4).
 *   Game state 0x8011EE90 (gp+0x22C, SF3 gp+0x250), transition flag 0x8011EE94 (gp+0x230, SF3 gp+0x254; the word
 *   reads 0 in gameplay, as in SF3), view controllers 0x8011F5D0 (gp+0x96C, SF3 gp+0x9E8; the second is set in
 *   two-player split screen, which keeps the orbit off), player 1 raw pad 0x801231CC and decoded pad 0x80122FEC
 *   (the decoder's no-multitap caller, both SF3 - 0x3060), follow object 0x801283AC (SF3 0x8012B5A0) and player
 *   record 0x80128438 (= follow + 0x8C as in SF3; debug server: same model as the follow object in free follow,
 *   controller mode +0x134 = 0; a different model in the level-start scenes, mode 17). L1 (first-person aim, mode
 *   9), R1 (lock, mode 3), Start (state 9) and scripted cameras (modes 16/17) hand back to the stock camera.
 * Debug server: mod_cmd sf2_right_stick_camera (registration, live hook words, handoffs, angles).
 * The code is shared with Syphon Filter 3: port-common/sf-engine/sf_right_stick_camera.c; this file holds SF2's values.
 * In the shared code: the eye source is the profile eye the reader at 0x80031464 (SF3 0x80031F2C) copies, and the
 * movement code reads the decoded RX/RY at 0x80021F3C and 0x80021F5C (SF3 0x800226E0, 0x80022700). */
#include "mod_plugins.h"
#include "sf_right_stick_camera.h"

#include <stdint.h>

static const sf_right_stick_camera_config k_sf2_right_stick_camera = {
    .id = "sf2.right-stick-camera",
    .command = "sf2_right_stick_camera",
    .env_override = "SF2_RIGHT_STICK_CAMERA",
    .status_angles = 1,
    /* Steps per camera update. About 25% quicker than SF3's 0.095 / 0.050: the user's
     * playtest (2026-12-13) asked for a slightly faster orbit at Normal. */
    .yaw_step = 0.120,
    .pitch_step = 0.063,
    .game_state = 0x8011EE90u,        /* SF3 0x80121B88 */
    .state_transition = 0x8011EE94u,  /* SF3 0x80121B8C */
    .view_controllers = 0x8011F5D0u,  /* SF3 0x80122320 */
    .second_view = 0x8011F5D0u + 4,
    .player_one_pad = 0x801231CCu,    /* SF3 0x8012622C */
    .decoded_pad = 0x80122FECu,       /* SF3 0x8012604C */
    .decoded_sticks = 6,              /* $s0+6/+7: the copied RX/RY */
    .follow = 0x801283ACu,            /* SF3 0x8012B5A0 */
    .follow_pivot = 4,
    .follow_model_bytes = 0x20,
    .player_follow = 0x80128438u,     /* SF3 0x8012B62C */
    .pad_hook_pc = 0x80021930u,
    .pad_hook_word = 0x0C03D622u,
    .eye_hook_pc = 0x800356A0u,
    .eye_hook_word = 0x0C00944Cu,
    .direction_hook_pc = 0x800356C8u,
    .direction_hook_word = 0x0C0094F0u,
    .pad_decoded_reg = 16,            /* s0 = decoded pad */
    .pad_raw_reg = 5,                 /* a1 = raw pad */
    .controller_reg = 18,             /* s2 = controller */
    .camera_reg = 17,                 /* s1 = camera */
    .eye_reg = 6,                     /* a2 = eye */
    .direction_reg = 16,              /* s0 = direction */
    .eye_sp_offset = 0x10,
    .direction_sp_offset = 0x20,
    .controller_profile = 0xA4,
    .controller_mode = 0x134,
    .camera_busy = 0x20,
    .profile_vector_mode = 0x514,
    .profile_eye = 0x51C,
};

uint32_t sf2_right_stick_camera_handoff(void) {
    return sf_right_stick_camera_handoffs();
}

PSX_MOD_CONSTRUCTOR(sf2_register_right_stick_camera) {
    sf_right_stick_camera_register(&k_sf2_right_stick_camera);
}
