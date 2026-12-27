#!/usr/bin/env bash
#
# Build and run the SmartMirror app -- on the Pi (eglfs, full screen) or on the
# desktop (a window).
#
#   Application/run.sh                    build, then run
#   Application/run.sh --rotate 90        ...if the picture is upside down on the panel
#   Application/run.sh --window 1080x1920 ...at 1:1 on a desktop (default: half size)
#   Application/run.sh --no-build         skip the build, just run
#   Application/run.sh --clean            delete the build dir first
#
# Anything this script doesn't recognise is passed straight through to the app,
# so `Application/run.sh --help` shows the app's own options. Ctrl-C quits
# (on a desktop also Q).
#
# It can be started from anywhere; it builds the whole repo (the root
# CMakeLists.txt), not just this folder.
#
# To build for the Pi on the desktop instead of on the Pi itself: pi-build.sh.
#
# Environment overrides:
#   BUILD_TYPE        CMake build type. Default: RelWithDebInfo on the Pi
#                     (optimised, still debuggable), Debug on a desktop.
#   QT_PREFIX         desktop only: the Qt install to build against.
#                     Default: ~/Qt/6.8.2/gcc_64 (the version matching the Pi).
#   QT_QPA_PLATFORM   e.g. QT_QPA_PLATFORM=eglfs to force eglfs, or wayland to
#                     check the script itself on a desktop.

set -euo pipefail

SCRIPT_DIR="$(dirname "$(readlink -f "$0")")"
REPO_DIR="$(dirname "$SCRIPT_DIR")"
cd "$REPO_DIR"

# Arch in the name so a build dir is never reused across host and Pi -- CMake
# bakes absolute compiler paths into CMakeCache.txt and they do not travel.
# Separate from VS Code's build/ for the same reason.
BUILD_DIR="$REPO_DIR/build-$(uname -m)"
APP="$BUILD_DIR/Application/smartmirror"

# The same test main.cpp uses: the kernel publishes the board name from the
# device tree, and x86 desktops have none.
ON_PI=0
if [[ -r /proc/device-tree/model ]] && tr -d '\0' </proc/device-tree/model | grep -q '^Raspberry Pi'; then
    ON_PI=1
fi

DO_BUILD=1
APP_ARGS=()

while (( $# )); do
    case "$1" in
        --no-build) DO_BUILD=0 ;;
        --clean)    rm -rf "$BUILD_DIR"; echo "removed $BUILD_DIR" ;;
        *)          APP_ARGS+=("$1") ;;
    esac
    shift
done

warn() { echo "!! $1" >&2; shift; for line in "$@"; do echo "   $line" >&2; done; }

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
if (( DO_BUILD )); then
    CMAKE=(cmake)
    CONFIGURE_ARGS=()
    BUILD_ARGS=()

    if (( ON_PI )); then
        CONFIGURE_ARGS+=(-DCMAKE_BUILD_TYPE="${BUILD_TYPE:-RelWithDebInfo}")
        # ccache is in the Pi's package list and makes rebuilds far less painful.
        if command -v ccache >/dev/null; then
            CONFIGURE_ARGS+=(-DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
        fi
        if command -v ninja >/dev/null; then
            CONFIGURE_ARGS+=(-G Ninja)
        fi
        # -j2 deliberately: on a 2 GB Pi a higher -j can OOM the link step.
        BUILD_ARGS+=(-j2)
    else
        CONFIGURE_ARGS+=(-DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Debug}")

        QT_PREFIX="${QT_PREFIX:-$HOME/Qt/6.8.2/gcc_64}"
        if [[ ! -d "$QT_PREFIX" ]]; then
            warn "No Qt at $QT_PREFIX. Set QT_PREFIX to your Qt 6.8 install."
            exit 1
        fi
        CONFIGURE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_PREFIX")

        # Qt Quick needs OpenGL headers that the Bazzite host doesn't have;
        # the VS Code Flatpak's SDK does (CLAUDE.md, "Gotchas"). So build in
        # there, unless we already are in a Flatpak or it isn't installed.
        if [[ ! -e /.flatpak-info ]] && command -v flatpak >/dev/null \
           && flatpak info com.visualstudio.code >/dev/null 2>&1; then
            CMAKE=(flatpak run --command=cmake com.visualstudio.code)
            CONFIGURE_ARGS+=(-G Ninja)       # the SDK has ninja
            echo ">> building inside the VS Code Flatpak (its SDK has the GL headers)"
        elif command -v ninja >/dev/null; then
            CONFIGURE_ARGS+=(-G Ninja)
        fi
    fi

    echo ">> configuring ($BUILD_DIR)"
    "${CMAKE[@]}" -B "$BUILD_DIR" -S "$REPO_DIR" "${CONFIGURE_ARGS[@]}" >/dev/null

    echo ">> building${BUILD_ARGS[*]:+ with ${BUILD_ARGS[*]}}"
    "${CMAKE[@]}" --build "$BUILD_DIR" "${BUILD_ARGS[@]+"${BUILD_ARGS[@]}"}"
fi

[[ -x "$APP" ]] || { warn "$APP not built"; exit 1; }

# ---------------------------------------------------------------------------
# Run. The checks on the Pi, the eglfs setup and the start itself are in one
# script, which the archive for the Pi (pi-build.sh) uses as well.
# ---------------------------------------------------------------------------
export SMARTMIRROR_APP="$APP"
exec "$REPO_DIR/deploy/smartmirror-run.sh" "${APP_ARGS[@]+"${APP_ARGS[@]}"}"
