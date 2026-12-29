/* Title config for psxrecomp/host/psxrecomp_codegen_host.
 * Wired only with -DPSX_SETUP_WIZARD=ON / -DSF2_SETUP_HOST=ON.
 *
 * Generate recompiles Disc 1 only. Before Generate, kit_discs.py finds and
 * checks Disc 2 and records the set in game.toml; a wrong dump stops before
 * anything is generated. With no Disc 2, the player can build Disc 1 only;
 * --prepare (the build without a window) never asks, warns and does that.
 * The shared host owns the paths, process handling and setup persistence. */

#include "codegen_setup.h"
#include "psxrecomp_codegen_host.h"

/* Rows shown until the player locates their own copies. The launcher shows the file NAME of an unlocated row as
 * the hint ("look for a file named ..."), and counts a row only while its path is not empty. The " (with its .bin)"
 * tail is load-bearing: the launcher matches a picked disc to a row by file name without its extension, and a row
 * named exactly "Syphon Filter 2 (USA) (Disc 1).cue" would swallow the player's Disc 1 as "the roster image"
 * (this placeholder, which does not exist) instead of recording it, so the row would stay "not located". */
static const RecompLauncherCDisc kDiscRoster[2] = {
    {1, NULL, "Syphon Filter 2 (USA) (Disc 1).cue (with its .bin)"},
    {2, NULL, "Syphon Filter 2 (USA) (Disc 2).cue (with its .bin)"},
};

static const PsxrecompCodegenHostConfig kCodegenConfig = {
    .display_name = "SyphonFilter2",
    .project_root_env = "SYPHONFILTER2RECOMP_PROJECT_ROOT",
    .build_dir_env = "SYPHONFILTER2RECOMP_BUILD_DIR",
    .force_setup_env = "SYPHONFILTER2RECOMP_FORCE_SETUP",
    .psxrecomp_cli_relpath = "psxrecomp/psxrecomp_cli.py",
    .seed_cfg_relpath = "game.toml",
    .game_toml_relpath = "game.toml",
    .gen_marker_relpath = "generated/SCUS_944.51_dispatch.c",
    .build_dir_name = "build-release",
    .cmake_target = "psx-runtime",
    .exe_basename = "SyphonFilter2_Recompiled",
    .prepare_note =
        "Uses your legal discs with the local psxrecomp SDK to generate "
        "BIOS + game C, then cmake --build. Disc 2 is checked and recorded "
        "for the disc change (it is not recompiled). The product lives under "
        "build-release/; reopening this setup exe forwards there.",
    .prepare_note_windows =
        "Uses your legal discs with the local psxrecomp SDK to generate "
        "BIOS + game C, then quits and rebuilds via a helper. Disc 2 is "
        "checked and recorded for the disc change (it is not recompiled). "
        "Afterward, this setup exe forwards to build-release/.",
    .prepare_note_no_cmake =
        "Uses your legal discs with the local psxrecomp SDK to generate "
        "BIOS + game C. Rebuild into build-release/, then relaunch this "
        "setup exe (it forwards to the product build).",
    .rebuild_cmake_options_file = "packaging/kit/cmake_options.txt",
    .disc_setup_roster = kDiscRoster,
    .disc_setup_roster_count = 2,
    .disc_setup_script_relpath = "scripts/kit_discs.py",
    .disc_setup_log_name = "setup_discs.log",
    .disc_setup_error_prefix = "kit_discs: ",
    .disc_setup_missing_prompt =
        "Disc 2 was not found next to Disc 1.\n\n"
        "Yes: build with Disc 1 only. The game plays up to the disc change; you can add Disc 2 "
        "later (see BUILD_FROM_DISC.txt).\n\n"
        "No: go back and pick your Disc 2 with Browse in the Disc 2 row.",
    .disc_setup_missing_title = "Syphon Filter 2 setup - Disc 2 missing",
    .disc_setup_missing_error =
        "Disc 2 was not found. Pick it with Browse in the Disc 2 row, then press Generate & rebuild "
        "again.",
    .disc_setup_wrong_dump_marker = "is not the Syphon Filter 2",
    .disc_setup_wrong_dump_error =
        "Disc 2 check failed: %s is not the Syphon Filter 2 (USA) Disc 2 dump this build expects "
        "(SCUS-94492). Nothing was changed. Pick the right Disc 2 and try again. Details: %s",
};

void psx_game_codegen_setup_apply(RecompLauncherCGameInfo* gi) {
    psxrecomp_codegen_host_apply(gi, &kCodegenConfig);
}

void psx_game_codegen_relaunch_or_exit(const char* disc_path) {
    psxrecomp_codegen_host_relaunch_or_exit(disc_path);
}

void psx_game_codegen_forward_if_built(int argc, char** argv) {
    psxrecomp_codegen_host_forward_if_built(&kCodegenConfig, argc, argv);
}
