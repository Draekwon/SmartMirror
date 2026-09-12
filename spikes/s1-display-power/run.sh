#!/usr/bin/env bash
#
# Build and run the S1/S2 spike on the Raspberry Pi.
#
#   ./run.sh                 build, then run with sensible Pi defaults
#   ./run.sh --manual        ...and drive the display with the keyboard
#   ./run.sh --cycles 20     ...and run the re-sync reliability test
#   ./run.sh --no-build      skip the build, just run
#   ./run.sh --clean         delete the build dir first
#
# Anything this script doesn't recognise is passed straight through to the app,
# so `./run.sh --help` shows the app's own options.

set -euo pipefail

cd "$(dirname "$(readlink -f "$0")")"

# Arch in the name so a build dir is never reused across host and Pi -- CMake
# bakes absolute compiler paths into CMakeCache.txt and they do not travel.
BUILD_DIR="build-$(uname -m)"
APP="$BUILD_DIR/s1-display-power"

DO_BUILD=1
APP_ARGS=()

for arg in "$@"; do
    case "$arg" in
        --no-build) DO_BUILD=0 ;;
        --clean)    rm -rf "$BUILD_DIR"; echo "removed $BUILD_DIR" ;;
        *)          APP_ARGS+=("$arg") ;;
    esac
done

# ---------------------------------------------------------------------------
# Preflight: fail with something actionable rather than a black screen.
# ---------------------------------------------------------------------------
QT_PLUGIN_DIR="$(ls -d /usr/lib/*/qt6/plugins/platforms 2>/dev/null | head -1 || true)"

if [[ -n "$QT_PLUGIN_DIR" && ! -e "$QT_PLUGIN_DIR/libqeglfs.so" ]]; then
    echo "!! No eglfs platform plugin in $QT_PLUGIN_DIR" >&2
    echo "   Without it Qt cannot render without a desktop. Try:" >&2
    echo "     sudo apt install qt6-base-dev" >&2
    exit 1
fi

# /dev/dri access is group-gated. Missing groups look like a cryptic EGL
# failure, so check up front.
for grp in video render; do
    if ! id -nG | tr ' ' '\n' | grep -qx "$grp"; then
        echo "!! You are not in the '$grp' group, so /dev/dri may be unreadable." >&2
        echo "   sudo usermod -aG video,render $USER   (then log out and back in)" >&2
    fi
done

# ---------------------------------------------------------------------------
# Pick the right DRM device.
#
# The Pi 4's GPU is exposed as TWO /dev/dri nodes: one for 3D (v3d) and one for
# display (vc4). The kernel makes no promise about which is card0 and which is
# card1, and if Qt opens the render-only node you get a silent black screen with
# no error at all.
#
# Only the display node has connectors, and the kernel publishes those in sysfs
# as /sys/class/drm/<card>-<CONNECTOR>. So the card with connector entries is
# the one we want -- no modetest needed.
# ---------------------------------------------------------------------------
find_display_card() {
    local dev name
    for dev in /dev/dri/card*; do
        [[ -e "$dev" ]] || continue
        name="$(basename "$dev")"
        # Any connector directory at all means this node drives outputs.
        if compgen -G "/sys/class/drm/${name}-*" >/dev/null; then
            echo "$dev"
            return 0
        fi
    done
    return 1
}

report_connectors() {
    local name="$1" path status conn
    for path in /sys/class/drm/${name}-*/status; do
        [[ -e "$path" ]] || continue
        status="$(<"$path")"
        conn="$(basename "$(dirname "$path")")"
        printf '     %-24s %s\n' "${conn#"${name}"-}" "$status"
    done
}

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
if (( DO_BUILD )); then
    CMAKE_EXTRA=()
    # ccache is in the Pi's package list and makes rebuilds far less painful.
    if command -v ccache >/dev/null; then
        CMAKE_EXTRA+=(-DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
    fi

    GEN=()
    command -v ninja >/dev/null && GEN=(-G Ninja)

    echo ">> configuring ($BUILD_DIR)"
    cmake -B "$BUILD_DIR" -S . "${GEN[@]}" "${CMAKE_EXTRA[@]}" >/dev/null

    # -j2 deliberately: on a 2 GB Pi a higher -j can OOM the link step.
    echo ">> building with -j2"
    cmake --build "$BUILD_DIR" -j2
fi

[[ -x "$APP" ]] || { echo "!! $APP not built" >&2; exit 1; }

# ---------------------------------------------------------------------------
# Run
# ---------------------------------------------------------------------------
# eglfs is the point on the Pi, but respect an override so the same script can
# be sanity-checked on a desktop (QT_QPA_PLATFORM=wayland ./run.sh).
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-eglfs}"

# Needed to get the panel back after a DPMS off on the Pi -- Qt otherwise may
# not re-set the mode, leaving the screen dead after wake.
export QT_QPA_EGLFS_ALWAYS_SET_MODE=1

if CARD="$(find_display_card)"; then
    CARD_NAME="$(basename "$CARD")"
    echo ">> display DRM node: $CARD"
    report_connectors "$CARD_NAME"

    # Pin the device explicitly. Only "device" is set -- outputs are left to Qt,
    # because Qt's output naming differs from the sysfs connector naming and
    # guessing it wrong would be another silent black screen.
    KMS_CONFIG="$BUILD_DIR/kms.json"
    printf '{ "device": "%s" }\n' "$CARD" > "$KMS_CONFIG"
    export QT_QPA_EGLFS_KMS_CONFIG="$KMS_CONFIG"
else
    echo ">> could not identify a DRM display node; letting Qt choose" >&2
    echo "   if the screen stays black, re-run with:" >&2
    echo "     QT_LOGGING_RULES='qt.qpa.*=true' $APP -platform eglfs" >&2
fi

echo ">> running: $APP ${APP_ARGS[*]-}"
echo
exec "$APP" "${APP_ARGS[@]+"${APP_ARGS[@]}"}"
