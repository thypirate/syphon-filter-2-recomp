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
 * Debug server: mod_cmd sf2_right_stick_camera (registration, live hook words, handoffs, angles). */
#include "cpu_state.h"
#include "mod_plugins.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID "sf2.right-stick-camera"
#define GAME_STATE 0x8011EE90u        /* SF3 0x80121B88 */
#define STATE_TRANSITION 0x8011EE94u  /* SF3 0x80121B8C */
#define VIEW_CONTROLLERS 0x8011F5D0u  /* SF3 0x80122320 */
#define PLAYER_ONE_PAD 0x801231CCu    /* SF3 0x8012622C */
#define DECODED_PAD 0x80122FECu       /* SF3 0x8012604C */
#define FOLLOW 0x801283ACu            /* SF3 0x8012B5A0 */
#define PLAYER_FOLLOW 0x80128438u     /* SF3 0x8012B62C */
#define PAD_HOOK_PC 0x80021930u
#define PAD_HOOK_WORD 0x0C03D622u
#define EYE_HOOK_PC 0x800356A0u
#define EYE_HOOK_WORD 0x0C00944Cu
#define DIRECTION_HOOK_PC 0x800356C8u
#define DIRECTION_HOOK_WORD 0x0C0094F0u
#define CONTROLLER_PROFILE 0xA4u
#define CONTROLLER_MODE 0x134u
#define PROFILE_VECTOR_MODE 0x514u
#define PROFILE_EYE 0x51Cu
#define PAD_AIM_BUTTONS 0x0C00u
#define PAD_START 0x0008u
#define MAX_YAW 2.85
#define MAX_PITCH 0.49
#define VERTICAL_ELEVATION 1.5707963267948966

typedef struct FollowView {
    uint32_t model, controller, camera;
    int32_t pivot[3];
    double ray[3], horizontal, radius;
} FollowView;

static int configured, override, inverted, deadzone;
static double sensitivity;
static unsigned registration_failures;
static uint32_t reserved_controller, reserved_camera, reserved_model;
static uint32_t pending_direction;
static unsigned stock_handoffs;
static double yaw, pitch;
static struct {
    double azimuth_sin, azimuth_cos;
    double orbited_sin, orbited_cos;
    double lift_sin, lift_cos;
} orbit_rotation;

/* Bits 0-2 are the pad decoder, eye and direction hooks, in that order. */
static unsigned hook_word_mismatches(void) {
    return (psx_mod_read_word(PAD_HOOK_PC) != PAD_HOOK_WORD) |
           ((psx_mod_read_word(EYE_HOOK_PC) != EYE_HOOK_WORD) << 1) |
           ((psx_mod_read_word(DIRECTION_HOOK_PC) != DIRECTION_HOOK_WORD) << 2);
}

static int orbit_enabled(void) {
    return !registration_failures &&
           (override >= 0 ? override : configured && gte_geometry_correction_enabled()) &&
           !hook_word_mismatches();
}

/* Value beyond the deadzone, rescaled to [-1, 1] on either side. */
static double stick_axis(uint8_t raw) {
    int value = (int)raw - 128;
    if (value > deadzone)
        return (double)(value - deadzone) / (127 - deadzone);
    if (value < -deadzone)
        return (double)(value + deadzone) / (128 - deadzone);
    return 0;
}

static int in_ram(uint32_t address, uint32_t size) {
    return !(address & 3) && address >= 0x80000000u && address <= 0x80200000u - size;
}

static int vector_address(uint32_t address) {
    return in_ram(address, 12) ||
           (!(address & 3) && address >= 0x1F800000u && address <= 0x1F800400u - 12);
}

static void reset_orbit(void) {
    reserved_controller = reserved_camera = reserved_model = 0;
    pending_direction = 0;
    yaw = 0;
    pitch = 0;
}

static void release_to_stock(void) {
    if (yaw != 0 || pitch != 0)
        ++stock_handoffs;
    reset_orbit();
}

uint32_t sf2_right_stick_camera_handoff(void) {
    return stock_handoffs;
}

static void reset_session(void) {
    override = -1;
    configured = 0;
    stock_handoffs = 0;
    reset_orbit();
}

/* Match the primary free-follow update. At pad decode the guest has not
 * built the stack eye yet. Read the same 3D source copied by 0x80031464 (SF3 0x80031F2C).
 * The eye hook also checks the actual call and the resulting stack vector. */
static int orbit_view(const struct CPUState* camera_cpu, FollowView* out) {
    if (psx_mod_read_word(GAME_STATE) ||
        psx_mod_read_word(STATE_TRANSITION) ||
        psx_mod_read_word(VIEW_CONTROLLERS + 4))
        return 0;

    out->model = psx_mod_read_word(FOLLOW);
    if (!in_ram(out->model, 0x20) || out->model != psx_mod_read_word(PLAYER_FOLLOW))
        return 0;
    out->controller = psx_mod_read_word(VIEW_CONTROLLERS);
    if (!in_ram(out->controller, CONTROLLER_MODE + 4) ||
        psx_mod_read_word(out->controller + CONTROLLER_MODE))
        return 0;
    const uint32_t view = psx_mod_read_word(out->controller);
    out->camera = in_ram(view, 4) ? psx_mod_read_word(view) : 0;
    if (!in_ram(out->camera, 0x24) || psx_mod_read_word(out->camera + 0x20))
        return 0;
    const uint32_t profile = psx_mod_read_word(out->controller + CONTROLLER_PROFILE);
    if (!in_ram(profile, PROFILE_EYE + 12) || !psx_mod_read_word(profile + PROFILE_VECTOR_MODE))
        return 0;

    uint32_t eye = profile + PROFILE_EYE;
    if (camera_cpu) {
        const uint32_t sp = camera_cpu->gpr[29];
        eye = camera_cpu->gpr[6];
        if (out->controller != camera_cpu->gpr[18] || out->camera != camera_cpu->gpr[17] ||
            eye != sp + 0x10 || !vector_address(eye) || !vector_address(sp + 0x20))
            return 0;
    }

    for (unsigned i = 0; i < 3; ++i) {
        out->pivot[i] = (int32_t)psx_mod_read_word(FOLLOW + 4 + i * 4);
        out->ray[i] = (double)(int32_t)psx_mod_read_word(eye + i * 4) - out->pivot[i];
    }
    out->horizontal = hypot(out->ray[0], out->ray[2]);
    out->radius = hypot(out->horizontal, out->ray[1]);
    return out->horizontal >= 16 && out->radius <= 1800;
}

static int can_orbit(uint32_t pad) {
    unsigned type = (pad >> 8) & 0xFFu;
    return !(pad & 0xFFu) && (type == 0x73 || type == 0x79) &&
           !((~(pad >> 16)) & (PAD_AIM_BUTTONS | PAD_START));
}

/* The pad decoder has copied RX/RY to $s0+6/+7. It will consume those
 * bytes for movement at 0x80021F3C and 0x80021F5C (SF3 0x800226E0, 0x80022700). Leave the SIO packet
 * intact for the orbit, and preserve the original buttons and left stick. */
static void reserve_right_stick(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (cpu->gpr[16] != DECODED_PAD || cpu->gpr[5] != PLAYER_ONE_PAD)
        return;

    FollowView view;
    if (!orbit_enabled() || !can_orbit(psx_mod_read_word(PLAYER_ONE_PAD)) ||
        !orbit_view(NULL, &view)) {
        release_to_stock();
        return;
    }
    if (view.controller != reserved_controller || view.camera != reserved_camera ||
        view.model != reserved_model)
        release_to_stock();
    reserved_controller = view.controller;
    reserved_camera = view.camera;
    reserved_model = view.model;
    if (psx_mod_read_half(DECODED_PAD + 6) != 0x8080)
        psx_mod_write_half(DECODED_PAD + 6, 0x8080);
}

static double approach(double current, double target, double step) {
    double delta = target - current;
    if (fabs(delta) <= 0.005)
        return target;
    /* Ease into the target so the last update flows into the held view. */
    return current + fmax(-step, fmin(step, delta * 0.4));
}

/* The primary camera updater passes a fresh game-space eye through sp+0x10.
 * Orbit that eye about the follow pivot before the guest builds its matrix. */
static void orbit_eye(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    pending_direction = 0;

    /* A different controller's update does not own the primary view. */
    if (cpu->gpr[18] != psx_mod_read_word(VIEW_CONTROLLERS))
        return;
    FollowView view;
    if (!reserved_controller || !orbit_enabled() ||
        !can_orbit(psx_mod_read_word(PLAYER_ONE_PAD)) || !orbit_view(cpu, &view) ||
        view.controller != reserved_controller || view.camera != reserved_camera ||
        view.model != reserved_model) {
        release_to_stock();
        return;
    }

    /* This runs once per game-camera update. Smooth Motion draws between
     * the resulting guest poses, through the ordinary world projections. */
    const double target_yaw = MAX_YAW * stick_axis(psx_mod_read_byte(PLAYER_ONE_PAD + 4));
    const double target_pitch = (inverted ? -MAX_PITCH : MAX_PITCH) *
                                stick_axis(psx_mod_read_byte(PLAYER_ONE_PAD + 5));
    /* Steps per camera update. About 25% quicker than SF3's 0.095 / 0.050: the user's
     * playtest (2026-12-13) asked for a slightly faster orbit at Normal. */
    yaw = approach(yaw, target_yaw, 0.120 * sensitivity);
    pitch = approach(pitch, target_pitch, 0.063 * sensitivity);
    if (yaw == 0 && pitch == 0)
        return;

    const uint32_t eye = cpu->gpr[6];
    const double* ray = view.ray;
    const double horizontal = view.horizontal;
    double azimuth = atan2(ray[0], ray[2]) + yaw;
    double original_elevation = atan2(-ray[1], horizontal);
    /* Pitch is an offset from the native elevation. Stop at the poles to
     * keep the boom on the same side of the vertical axis. */
    double elevation = fmax(-VERTICAL_ELEVATION,
                            fmin(VERTICAL_ELEVATION, original_elevation + pitch));
    double lift = elevation - original_elevation;
    orbit_rotation.azimuth_sin = ray[0] / horizontal;
    orbit_rotation.azimuth_cos = ray[2] / horizontal;
    orbit_rotation.orbited_sin = sin(azimuth);
    orbit_rotation.orbited_cos = cos(azimuth);
    orbit_rotation.lift_sin = sin(lift);
    orbit_rotation.lift_cos = cos(lift);

    double new_horizontal = view.radius * cos(elevation);
    double orbit[3] = {new_horizontal * orbit_rotation.orbited_sin, -view.radius * sin(elevation),
                       new_horizontal * orbit_rotation.orbited_cos};
    for (unsigned i = 0; i < 3; ++i) {
        int32_t position = view.pivot[i] + (int32_t)lround(orbit[i]);
        psx_mod_write_word(eye + i * 4, (uint32_t)position);
    }
    pending_direction = cpu->gpr[29] + 0x20;
}

/* Rotate the stock optical axis with the boom. Some stock look targets are
 * far ahead of the player. Preserving that world point during an orbit would
 * swing the player out of frame. This keeps the stock framing at every angle. */
static void orbit_direction(struct CPUState* cpu, uint32_t pc) {
    (void)pc;
    if (!pending_direction)
        return;
    uint32_t direction = cpu->gpr[16];
    uint32_t expected = pending_direction;
    pending_direction = 0;
    if (direction != expected)
        return;

    double x = (int32_t)psx_mod_read_word(direction);
    double up = -(double)(int32_t)psx_mod_read_word(direction + 4);
    double z = (int32_t)psx_mod_read_word(direction + 8);
    double side = x * orbit_rotation.azimuth_cos - z * orbit_rotation.azimuth_sin;
    double forward = x * orbit_rotation.azimuth_sin + z * orbit_rotation.azimuth_cos;
    double tilted_forward = forward * orbit_rotation.lift_cos - up * orbit_rotation.lift_sin;
    double tilted_up = forward * orbit_rotation.lift_sin + up * orbit_rotation.lift_cos;
    double rotated[3] = {
        side * orbit_rotation.orbited_cos + tilted_forward * orbit_rotation.orbited_sin,
        -tilted_up,
        tilted_forward * orbit_rotation.orbited_cos - side * orbit_rotation.orbited_sin,
    };
    for (unsigned i = 0; i < 3; ++i)
        psx_mod_write_word(direction + i * 4, (uint32_t)(int32_t)lround(rotated[i]));
}

static void read_options(void) {
    char value[24];
    configured = psx_mod_current_option_value("orbit", value, sizeof value) && !strcmp(value, "on");
    inverted = psx_mod_current_option_value("invert_y", value, sizeof value) && !strcmp(value, "true");
    sensitivity = 1.0;
    if (psx_mod_current_option_value("sensitivity", value, sizeof value)) {
        if (!strcmp(value, "slow"))
            sensitivity = 0.75;
        if (!strcmp(value, "fast"))
            sensitivity = 1.30;
    }
    deadzone = 24;
    if (psx_mod_current_option_value("deadzone", value, sizeof value)) {
        if (!strcmp(value, "small"))
            deadzone = 12;
        if (!strcmp(value, "large"))
            deadzone = 38;
    }
}

static void activate(void) {
    read_options();
    const char* setting = getenv("SF2_RIGHT_STICK_CAMERA");
    override = setting && !strcmp(setting, "1") ? 1 :
               setting && !strcmp(setting, "0") ? 0 : -1;
    reset_orbit();
}

static int option_changed(const char* option, const char* value) {
    (void)option;
    (void)value;
    read_options();
    return 1;
}

static int status(const char* args, char* reply, int cap) {
    (void)args;
    snprintf(reply, cap,
             "enabled=%d registration_failures=0x%x hook_word_mismatches=0x%x stock_handoffs=%u reserved=%d "
             "yaw=%.3f pitch=%.3f",
             orbit_enabled(), registration_failures, hook_word_mismatches(), stock_handoffs, reserved_controller != 0,
             yaw, pitch);
    return 1;
}

PSX_MOD_CONSTRUCTOR(sf2_register_right_stick_camera) {
    (void)psx_mod_register_session_reset_plugin(ID, reset_session);
    (void)psx_mod_register_activation_plugin(ID, activate);
    (void)psx_mod_register_option_changed_plugin(ID, option_changed);
    (void)psx_mod_register_savestate_plugin(ID, reset_orbit);
    if (!psx_mod_register_instruction_plugin(ID, PAD_HOOK_PC, PAD_HOOK_WORD, reserve_right_stick))
        registration_failures |= 1u;
    if (!psx_mod_register_instruction_plugin(ID, EYE_HOOK_PC, EYE_HOOK_WORD, orbit_eye))
        registration_failures |= 2u;
    if (!psx_mod_register_instruction_plugin(ID, DIRECTION_HOOK_PC, DIRECTION_HOOK_WORD, orbit_direction))
        registration_failures |= 4u;
    (void)psx_mod_register_command("sf2_right_stick_camera", status);
}
