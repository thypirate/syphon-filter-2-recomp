#!/usr/bin/env bash
# Build SyphonFilter2 Recompiled on this machine from your own discs (Linux and macOS).
#
#   ./build_from_disc.sh "/path/to/Syphon Filter 2 (USA) (Disc 1).cue" [--disc2 "/path/to/...(Disc 2).cue"]
#                        [--bios /path/to/SCPH1001.BIN] [--app]
#
# Runs the framework's headless pipeline (psxrecomp/docs/LOCAL_CODEGEN_SDK.md):
#   psxrecomp_cli.py generate  checks Disc 1 against game.toml, recompiles the game into generated/
#   scripts/kit_discs.py       checks Disc 2 (packaging/kit/disc2.toml) and records both discs in game.toml
#                              (without --disc2 it looks next to Disc 1, then asks; Enter builds Disc 1 only)
#   psxrecomp_cli.py rebuild   builds build-release/SyphonFilter2_Recompiled (downloads the portable
#                              cmake-clang toolchain once, or uses cmake/ninja/clang already on PATH)
# --bios also compiles the SCPH-1001 BIOS backend from your dump. --app (macOS) wraps the result in a .app.
# Nothing is uploaded anywhere; the discs and BIOS stay where they are.
set -euo pipefail

KIT="$(cd "$(dirname "$0")" && pwd)"
cd "${KIT}"
EXE_NAME="SyphonFilter2_Recompiled"
DISC=""
DISC2=""
BIOS=""
MAKE_APP=0

die() { echo "error: $*" >&2; exit 1; }

while [[ $# -gt 0 ]]; do
  case "$1" in
    --bios) BIOS="${2:?--bios needs a path}"; shift 2 ;;
    --disc2) DISC2="${2:?--disc2 needs a path}"; shift 2 ;;
    --app) MAKE_APP=1; shift ;;
    -h|--help) sed -n '2,14p' "${KIT}/$(basename "$0")" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*) die "unknown option $1" ;;
    *) DISC="$1"; shift ;;
  esac
done

if [[ -z "${DISC}" ]]; then
  read -r -p "Drag your Syphon Filter 2 (USA) Disc 1 .cue file here and press Enter: " DISC
fi
# Terminals quote dragged paths; accept 'x', "x" and backslash-escaped spaces.
DISC="${DISC%\'}"; DISC="${DISC#\'}"; DISC="${DISC%\"}"; DISC="${DISC#\"}"; DISC="${DISC//\\ / }"
DISC="${DISC%"${DISC##*[![:space:]]}"}"
[[ -f "${DISC}" ]] || die "disc not found: ${DISC}"
DISC="$(cd "$(dirname "${DISC}")" && pwd)/$(basename "${DISC}")"
if [[ -n "${DISC2}" ]]; then
  [[ -f "${DISC2}" ]] || die "Disc 2 not found: ${DISC2}"
  DISC2="$(cd "$(dirname "${DISC2}")" && pwd)/$(basename "${DISC2}")"
fi
if [[ -n "${BIOS}" ]]; then
  [[ -f "${BIOS}" ]] || die "BIOS not found: ${BIOS}"
  BIOS="$(cd "$(dirname "${BIOS}")" && pwd)/$(basename "${BIOS}")"
fi

PY=""
for cand in python3.13 python3.12 python3.11 python3 python; do
  if command -v "${cand}" >/dev/null 2>&1 && \
     "${cand}" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' 2>/dev/null; then
    PY="$(command -v "${cand}")"
    break
  fi
done
[[ -n "${PY}" ]] || die "Python 3.11 or newer is required (python.org, or your package manager)"

# macOS: name the SDK explicitly (CMake reads SDKROOT); a stale Command Line Tools tree otherwise wins.
if [[ "$(uname -s)" == Darwin && -z "${SDKROOT:-}" ]] && command -v xcrun >/dev/null 2>&1; then
  SDKROOT="$(xcrun --show-sdk-path 2>/dev/null || true)"
  [[ -n "${SDKROOT}" ]] && export SDKROOT
fi

VERSION="$(tr -d '[:space:]' < VERSION)"
echo "== SyphonFilter2 Recompiled ${VERSION}: build from ${DISC}"

# Toolchain: cmake + ninja + a C/C++ compiler already on PATH are used as they are (Linux needs the system
# packages for SDL3 anyway). Otherwise the framework downloads its portable cmake-clang pack once (about
# 100 MB on macOS, 800 MB on Linux) into its shared cache. SF2_KIT_TOOLCHAIN=pack|system forces one.
TOOLCHAIN_ARGS=()
case "${SF2_KIT_TOOLCHAIN:-auto}" in
  system) TOOLCHAIN_ARGS=(--no-toolchain-download) ;;
  pack) ;;
  auto)
    if command -v cmake >/dev/null 2>&1 && command -v ninja >/dev/null 2>&1 && \
       { command -v c++ >/dev/null 2>&1 || command -v clang++ >/dev/null 2>&1 || command -v g++ >/dev/null 2>&1; }; then
      TOOLCHAIN_ARGS=(--no-toolchain-download)
      echo "== using cmake/ninja/compiler from PATH"
    else
      echo "== cmake or ninja not on PATH: the framework will download its portable toolchain"
    fi
    ;;
  *) die "SF2_KIT_TOOLCHAIN must be auto, system or pack" ;;
esac

GEN_ARGS=(generate --config game.toml --project-root "${KIT}" --disc "${DISC}")
[[ -n "${BIOS}" ]] && GEN_ARGS+=(--bios "${BIOS}")
"${PY}" psxrecomp/psxrecomp_cli.py "${GEN_ARGS[@]}" ${TOOLCHAIN_ARGS[@]+"${TOOLCHAIN_ARGS[@]}"}

# Disc 2: checked against packaging/kit/disc2.toml, then both discs go in game.toml's [game] discs (disc change).
if [[ -n "${DISC2}" ]]; then
  "${PY}" -I scripts/kit_discs.py --disc1 "${DISC}" --disc2 "${DISC2}"
else
  "${PY}" -I scripts/kit_discs.py --disc1 "${DISC}" --ask
fi

# The flavor of every SF2 build: PGXP hooks (always on in CMakeLists.txt), ENHANCED execution, SDL3. Keep in step
# with Build_From_Disc.cmd, scripts/build_kit_cache.sh and codegen_setup.c (kRebuildCmakeExtra).
"${PY}" psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root "${KIT}" \
  --build-dir build-release --exe-basename "${EXE_NAME}" --no-pgo ${TOOLCHAIN_ARGS[@]+"${TOOLCHAIN_ARGS[@]}"} \
  --cmake-extra=-DPSX_EXECUTION_PROFILE=ENHANCED \
  --cmake-extra=-DPSX_SDL_BACKEND=SDL3 \
  --cmake-extra=-DPSX_PGXP_VARIANT=OFF \
  --cmake-extra=-DBUILD_TESTING=OFF \
  "--cmake-extra=-DPSX_GAME_VERSION=${VERSION}"

EXE="${KIT}/build-release/${EXE_NAME}"
[[ -x "${EXE}" ]] || die "build finished but ${EXE} is missing"

# A launcher that remembers where Disc 1 (and the BIOS) are; game.toml's [game] discs knows Disc 2. Extra arguments
# pass through to the game.
PLAY="${KIT}/build-release/play.sh"
{
  echo '#!/usr/bin/env bash'
  echo 'cd "$(dirname "$0")" || exit 1'
  printf 'exec ./%s --disc %q' "${EXE_NAME}" "${DISC}"
  [[ -n "${BIOS}" ]] && printf ' --bios %q' "${BIOS}"
  echo ' "$@"'
} > "${PLAY}"
chmod 755 "${PLAY}"

if [[ "${MAKE_APP}" == 1 ]]; then
  [[ "$(uname -s)" == Darwin ]] || die "--app is for macOS"
  bash psxrecomp/tools/package_release_macos.sh --repo "${KIT}" --build "${KIT}/build-release" \
    --bin "${EXE_NAME}" --app-name "SyphonFilter2 Recompiled" --package SyphonFilter2 \
    --bundle-id io.github.thypirate.syphonfilter2recomp --version "v${VERSION}" \
    --game-config game.toml --out "${KIT}/release-macos" --no-zip
fi

echo
echo "Done. Play with:  ${PLAY}"
echo "Your saves and settings live in ${KIT}/build-release/."
