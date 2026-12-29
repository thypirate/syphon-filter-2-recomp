/* Title config for psxrecomp/host/psxrecomp_codegen_host.
 * Wired only when the build opts into -DPSX_SETUP_WIZARD=ON (the setup launcher, -DSF2_SETUP_HOST=ON).
 *
 * Two discs. Syphon Filter 2 ships on two discs; generate recompiles Disc 1 only, and the runtime learns Disc 2
 * from game.toml's [game] discs roster. The framework host offers a Disc 1 / Disc 2 wizard only when game.toml
 * already lists two discs, which a fresh kit's game.toml does not (the paths are the player's). So this file:
 *   - gives the wizard a two-row disc roster when setup is needed and game.toml lists no set yet;
 *   - keeps the paths the player located (persist_setup_discs) and hands Disc 1 + BIOS to the host as before;
 *   - runs scripts/kit_discs.py before Generate, the same script Build_From_Disc.cmd runs: it finds Disc 2 next to
 *     Disc 1 when its row is empty, checks Disc 2 against packaging/kit/disc2.toml and records both discs in
 *     game.toml. A Disc 2 that fails the check stops the build with game.toml unchanged. With no Disc 2 the player
 *     is asked first, then the build goes on with Disc 1 only and kit_discs.py's warning;
 *   - does the same for --prepare (the build without a window), which never asks: with no Disc 2 next to Disc 1 it
 *     warns and builds with Disc 1 only. */

#include "codegen_setup.h"

#include "psxrecomp_codegen_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <sys/stat.h>
#  include <unistd.h>
#endif

static int sf2_prepare_discs(const char* disc_path, char* err_msg, size_t err_cap,
                             RecompLauncherCPrepareProgressFn on_progress, void* progress_ctx);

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
    /* The flavor every player build gets: the kit's options file, read by `rebuild` (its windows: lines on Windows). */
    .rebuild_cmake_options_file = "packaging/kit/cmake_options.txt",
    .prepare_discs = sf2_prepare_discs,
};

/* ---- two-disc wizard ------------------------------------------------------------------------------------------ */

/* Rows shown until the player locates their own copies. The launcher shows the file NAME of an unlocated row as
 * the hint ("look for a file named ..."), and counts a row only while its path is not empty. The " (with its .bin)"
 * tail is load-bearing: the launcher matches a picked disc to a row by file name without its extension, and a row
 * named exactly "Syphon Filter 2 (USA) (Disc 1).cue" would swallow the player's Disc 1 as "the roster image"
 * (this placeholder, which does not exist) instead of recording it, so the row would stay "not located". */
static const RecompLauncherCDisc kDiscRoster[2] = {
    {1, NULL, "Syphon Filter 2 (USA) (Disc 1).cue (with its .bin)"},
    {2, NULL, "Syphon Filter 2 (USA) (Disc 2).cue (with its .bin)"},
};

static char g_slot[2][1024];   /* what the player located, row by row ("" = not located) */
static int (*g_host_persist)(void* ctx, const char* rom_path, const char* bios_path);
static int (*g_host_prepare)(const char* source_path, char* out_path, size_t out_cap, char* err_msg,
                             size_t err_cap, RecompLauncherCPrepareProgressFn on_progress, void* progress_ctx);

static int sf2_is_file(const char* p) {
    if (!p || !p[0]) return 0;
#if defined(_WIN32)
    {
        const DWORD a = GetFileAttributesA(p);
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    }
#else
    {
        struct stat st;
        return stat(p, &st) == 0 && S_ISREG(st.st_mode);
    }
#endif
}

static void sf2_absolute(const char* in, char* out, size_t cap) {
#if defined(_WIN32)
    const DWORD n = GetFullPathNameA(in, (DWORD)cap, out, NULL);
    if (n == 0 || n >= cap) snprintf(out, cap, "%s", in);
#else
    char* r = realpath(in, NULL);
    snprintf(out, cap, "%s", r ? r : in);
    free(r);
#endif
}

/* The kit (or repo) root: the folder holding scripts/kit_discs.py, found as the host finds its project root --
 * the root env var, then the working folder and its parents, then the exe's folder and its parents. */
static int sf2_has_kit_discs(const char* dir) {
    char p[1200];
    snprintf(p, sizeof(p), "%s/scripts/kit_discs.py", dir);
    return sf2_is_file(p);
}

static int sf2_walk_up(const char* start, char* out, size_t cap) {
    char d[1024];
    snprintf(d, sizeof(d), "%s", start);
    for (;;) {
        char* cut;
        if (sf2_has_kit_discs(d)) {
            snprintf(out, cap, "%s", d);
            return 1;
        }
        cut = strrchr(d, '/');
#if defined(_WIN32)
        {
            char* b = strrchr(d, '\\');
            if (b && (!cut || b > cut)) cut = b;
        }
#endif
        if (!cut || cut == d) return 0;
#if defined(_WIN32)
        if (cut == d + 2 && d[1] == ':') return 0;   /* "C:\" -- top of the drive */
#endif
        *cut = '\0';
    }
}

static int sf2_find_root(char* out, size_t cap) {
    char d[1024];
    const char* env = getenv(kCodegenConfig.project_root_env);
    if (env && env[0] && sf2_has_kit_discs(env)) {
        snprintf(out, cap, "%s", env);
        return 1;
    }
#if defined(_WIN32)
    if (GetCurrentDirectoryA((DWORD)sizeof(d), d) && sf2_walk_up(d, out, cap)) return 1;
    {
        const DWORD n = GetModuleFileNameA(NULL, d, (DWORD)sizeof(d));
        if (n > 0 && n < sizeof(d)) {
            char* cut = strrchr(d, '\\');
            if (cut) *cut = '\0';
            if (sf2_walk_up(d, out, cap)) return 1;
        }
    }
#else
    if (getcwd(d, sizeof(d)) && sf2_walk_up(d, out, cap)) return 1;
#endif
    return 0;
}

/* The Python that Generate uses: the host puts the toolchain pack's CPython in RETCOMM_PYTHON once the build
 * tools are ready (wizard page 0 runs before Generate). Else PYTHON, else the py launcher / python3. */
static void sf2_python_cmd(char* out, size_t cap) {
    const char* keys[] = {"RETCOMM_PYTHON", "PYTHON", NULL};
    int i;
    for (i = 0; keys[i]; ++i) {
        const char* e = getenv(keys[i]);
        if (e && e[0] && sf2_is_file(e)) {
            snprintf(out, cap, "\"%s\"", e);
            return;
        }
    }
#if defined(_WIN32)
    snprintf(out, cap, "py -3");
#else
    snprintf(out, cap, "python3");
#endif
}

/* Run a command line in `root` with stdout+stderr into `log`. Returns the exit status, or -1 when it did not run. */
static int sf2_run_logged(const char* cmdline, const char* root, const char* log) {
#if defined(_WIN32)
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE out, in;
    DWORD code = (DWORD)-1;
    char cmd[8192];
    BOOL ok;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    out = CreateFileA(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) return -1;
    in = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in;
    si.hStdOutput = out;
    si.hStdError = out;
    memset(&pi, 0, sizeof(pi));
    snprintf(cmd, sizeof(cmd), "%s", cmdline);
    ok = CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, root, &si, &pi);
    if (ok) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(out);
    if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
    return ok ? (int)code : -1;
#else
    char cmd[8192];
    int st;
    snprintf(cmd, sizeof(cmd), "cd \"%s\" && %s </dev/null >\"%s\" 2>&1", root, cmdline, log);
    st = system(cmd);
    if (st == -1) return -1;
    return (st >> 8) & 0xff;
#endif
}

/* First log line that starts with `prefix` (its text after the prefix), else "". */
static void sf2_log_line(const char* log, const char* prefix, char* out, size_t cap) {
    char line[2048];
    FILE* f = fopen(log, "rb");
    const size_t n = strlen(prefix);
    out[0] = '\0';
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (strncmp(line, prefix, n) == 0) {
            snprintf(out, cap, "%s", line + n);
            break;
        }
    }
    fclose(f);
}

static int sf2_ask_disc1_only(void) {
#if defined(_WIN32)
    return MessageBoxA(NULL,
                       "Disc 2 was not found next to Disc 1.\n\n"
                       "Yes: build with Disc 1 only. The game plays up to the disc change; you can add Disc 2 "
                       "later (see BUILD_FROM_DISC.txt).\n\n"
                       "No: go back and pick your Disc 2 with Browse in the Disc 2 row.",
                       "Syphon Filter 2 setup - Disc 2 missing",
                       MB_YESNO | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
#else
    return 1;   /* no dialog here: build Disc 1 only, kit_discs.py prints the warning */
#endif
}

static int sf2_persist_setup_discs(void* ctx, const char* const* disc_paths, int disc_count, const char* bios_path) {
    int i;
    for (i = 0; i < 2; ++i) {
        const char* p = (disc_paths && i < disc_count && disc_paths[i]) ? disc_paths[i] : "";
        if (sf2_is_file(p))
            sf2_absolute(p, g_slot[i], sizeof(g_slot[i]));
        else
            g_slot[i][0] = '\0';   /* the row's placeholder name, or nothing */
    }
    /* disc.cfg / bios.cfg as the host writes them for one disc: Disc 1 (the boot disc) and the BIOS pick. */
    return g_host_persist ? g_host_persist(ctx, g_slot[0][0] ? g_slot[0] : NULL, bios_path) : 0;
}

/* Find Disc 2 when `located2` is empty, check it and record the discs in game.toml with scripts/kit_discs.py. `ask`:
 * a missing Disc 2 needs the player's yes; without it the build goes on with Disc 1 only and a warning. Returns 1 to go
 * on to Generate, -1 for a Disc 2 that fails its check, 0 for any other failure (err_msg says why). */
static int sf2_record_discs(const char* disc1, const char* located2, int ask, char* err_msg, size_t err_cap,
                            RecompLauncherCPrepareProgressFn on_progress, void* progress_ctx) {
    char root[1024], py[1200], disc2[1024], log[1200], cmd[6000], msg[1024];
    int rc;

    if (!sf2_find_root(root, sizeof(root))) return 1;   /* a source checkout without the kit scripts: one disc */
    snprintf(disc2, sizeof(disc2), "%s", located2);
    sf2_python_cmd(py, sizeof(py));
#if defined(_WIN32)
    snprintf(log, sizeof(log), "%s\\setup_discs.log", root);
#else
    snprintf(log, sizeof(log), "%s/setup_discs.log", root);
#endif

    if (!disc2[0]) {
        if (on_progress) on_progress(progress_ctx, 0.01f, "Looking for Disc 2 next to Disc 1...");
        snprintf(cmd, sizeof(cmd), "%s -I scripts/kit_discs.py --disc1 \"%s\" --find-disc2", py, disc1);
        rc = sf2_run_logged(cmd, root, log);
        if (rc < 0) {
            snprintf(err_msg, err_cap,
                     "Python could not be started to check the discs. Install the build tools (page 1 of this "
                     "setup) and try again.");
            return 0;
        }
        sf2_log_line(log, "DISC2=", disc2, sizeof(disc2));
        if (disc2[0] && !sf2_is_file(disc2)) disc2[0] = '\0';
        if (!disc2[0] && ask && !sf2_ask_disc1_only()) {
            snprintf(err_msg, err_cap,
                     "Disc 2 was not found. Pick it with Browse in the Disc 2 row, then press Generate & rebuild "
                     "again.");
            return 0;
        }
    }

    if (on_progress)
        on_progress(progress_ctx, 0.02f, disc2[0] ? "Checking Disc 2..." : "Recording Disc 1 only...");
    if (disc2[0])
        snprintf(cmd, sizeof(cmd), "%s -I scripts/kit_discs.py --disc1 \"%s\" --disc2 \"%s\"", py, disc1, disc2);
    else
        snprintf(cmd, sizeof(cmd), "%s -I scripts/kit_discs.py --disc1 \"%s\"", py, disc1);
    rc = sf2_run_logged(cmd, root, log);
    if (rc != 0) {
        sf2_log_line(log, "kit_discs: ", msg, sizeof(msg));
        if (rc == 1 && disc2[0] && strstr(msg, "is not the Syphon Filter 2")) {
            snprintf(err_msg, err_cap,
                     "Disc 2 check failed: %s is not the Syphon Filter 2 (USA) Disc 2 dump this build expects "
                     "(SCUS-94492). Nothing was changed. Pick the right Disc 2 and try again. Details: %s",
                     strrchr(disc2, '\\') ? strrchr(disc2, '\\') + 1
                                          : (strrchr(disc2, '/') ? strrchr(disc2, '/') + 1 : disc2),
                     log);
            return -1;
        }
        snprintf(err_msg, err_cap, "Recording the discs failed (%s). Details: %s",
                 msg[0] ? msg : (rc < 0 ? "Python could not be started" : "see the log"), log);
        return 0;
    }
    if (!disc2[0] && on_progress)
        on_progress(progress_ctx, 0.02f, "WARNING: building with Disc 1 only (no Disc 2).");
    return 1;
}

/* The wizard's Generate. */
static int sf2_prepare_with_discs(const char* source_path, char* out_path, size_t out_cap, char* err_msg,
                                  size_t err_cap, RecompLauncherCPrepareProgressFn on_progress,
                                  void* progress_ctx) {
    char disc1[1024];

    if (g_slot[0][0] && sf2_is_file(g_slot[0]))
        snprintf(disc1, sizeof(disc1), "%s", g_slot[0]);
    else if (source_path && sf2_is_file(source_path))
        sf2_absolute(source_path, disc1, sizeof(disc1));
    else {
        snprintf(err_msg, err_cap, "Pick your Disc 1 image (.cue) in the Disc 1 row first.");
        return 0;
    }
    if (sf2_record_discs(disc1, sf2_is_file(g_slot[1]) ? g_slot[1] : "", 1, err_msg, err_cap, on_progress,
                         progress_ctx) != 1)
        return 0;
    return g_host_prepare(disc1, out_path, out_cap, err_msg, err_cap, on_progress, progress_ctx);
}

/* --prepare (no window, never asks): Disc 2 comes from Disc 1's folder. */
static int sf2_prepare_discs(const char* disc_path, char* err_msg, size_t err_cap,
                             RecompLauncherCPrepareProgressFn on_progress, void* progress_ctx) {
    return sf2_record_discs(disc_path, "", 0, err_msg, err_cap, on_progress, progress_ctx);
}

void psx_game_codegen_setup_apply(RecompLauncherCGameInfo* gi) {
    psxrecomp_codegen_host_apply(gi, &kCodegenConfig);
    if (!gi || !gi->prepare_with_progress || !gi->persist_setup) return;
    if (gi->prepare_with_progress != sf2_prepare_with_discs) g_host_prepare = gi->prepare_with_progress;
    g_host_persist = gi->persist_setup;
    /* A game.toml that already lists the set (an earlier build) keeps its rows; a fresh kit gets the two rows. */
    if (gi->num_discs < 2 || !gi->discs) {
        gi->discs = kDiscRoster;
        gi->num_discs = 2;
    }
    /* Ours in both cases, so the discs are recorded once, by kit_discs.py, after Disc 2's check. */
    gi->persist_setup_discs = sf2_persist_setup_discs;
    gi->prepare_with_progress = sf2_prepare_with_discs;
}

void psx_game_codegen_relaunch_or_exit(const char* disc_path) {
    psxrecomp_codegen_host_relaunch_or_exit(disc_path);
}

void psx_game_codegen_forward_if_built(int argc, char** argv) {
    psxrecomp_codegen_host_forward_if_built(&kCodegenConfig, argc, argv);
}
