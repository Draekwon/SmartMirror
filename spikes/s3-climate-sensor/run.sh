#!/usr/bin/env bash
#
# Build and run the S3 climate-sensor spike on the Raspberry Pi.
#
#   ./run.sh                 build, check the sensor, run on eglfs
#   ./run.sh --interval 2    ...measuring every 2 s instead of 5
#   ./run.sh --rotate 90     ...if the text is upside down (panel turned the other way)
#   ./run.sh --no-build      skip the build, just run
#   ./run.sh --clean         delete the build dir first
#
# Anything this script doesn't recognise is passed straight through to the app,
# so `./run.sh --help` shows the app's own options. Ctrl-C quits.

set -euo pipefail

cd "$(dirname "$(readlink -f "$0")")"

# Arch in the name so a build dir is never reused across host and Pi -- CMake
# bakes absolute compiler paths into CMakeCache.txt and they do not travel.
BUILD_DIR="build-$(uname -m)"
APP="$BUILD_DIR/s3-climate-sensor"

I2C_DEV=/dev/i2c-1
I2C_BUS=1
SHT31_ADDR=0x44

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
# Preflight (display): fail with something actionable rather than a black
# screen. Same checks as S1.
# ---------------------------------------------------------------------------
QT_PLUGIN_DIR="$(ls -d /usr/lib/*/qt6/plugins/platforms 2>/dev/null | head -1 || true)"

if [[ -n "$QT_PLUGIN_DIR" && ! -e "$QT_PLUGIN_DIR/libqeglfs.so" ]]; then
    echo "!! No eglfs platform plugin in $QT_PLUGIN_DIR" >&2
    echo "   Without it Qt cannot render without a desktop. Try:" >&2
    echo "     sudo apt install qt6-base-dev" >&2
    exit 1
fi

for grp in video render; do
    if ! id -nG | tr ' ' '\n' | grep -qx "$grp"; then
        echo "!! You are not in the '$grp' group, so /dev/dri may be unreadable." >&2
        echo "   sudo usermod -aG video,render $USER   (then log out and back in)" >&2
    fi
done

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
if (( DO_BUILD )); then
    CMAKE_EXTRA=()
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
# Preflight (sensor). Done after the build so the verdict is the last thing on
# screen before the app starts. These only warn: the app runs either way and
# shows the failure on the panel, which is itself part of what's being tested.
# ---------------------------------------------------------------------------
echo ">> checking the SHT31"

# i2cdetect lives in /usr/sbin, which isn't on a normal user's PATH on Debian.
I2CDETECT="$(command -v i2cdetect || echo /usr/sbin/i2cdetect)"

if [[ ! -e "$I2C_DEV" ]]; then
    echo "!! $I2C_DEV does not exist -- I2C is not enabled." >&2
    echo "   sudo raspi-config  ->  Interface Options  ->  I2C, then reboot" >&2
elif [[ ! -r "$I2C_DEV" || ! -w "$I2C_DEV" ]]; then
    echo "!! No read/write access to $I2C_DEV." >&2
    echo "   sudo usermod -aG i2c $USER   (then log out and back in)" >&2
elif [[ ! -x "$I2CDETECT" ]]; then
    echo "   (i2cdetect not found, skipping the bus probe -- sudo apt install i2c-tools)"
else
    # Probe only 0x44, not the whole bus. For this address i2cdetect uses an
    # SMBus "quick write": START, address, STOP, no data -- the SHT31 ACKs it
    # and does nothing.
    probe="$("$I2CDETECT" -y "$I2C_BUS" "$SHT31_ADDR" "$SHT31_ADDR" 2>&1 || true)"

    if grep -q 'UU' <<<"$probe"; then
        # UU = a kernel driver has bound this address. The library's
        # ioctl(I2C_SLAVE) then fails with EBUSY, and since it doesn't check
        # the return value, the fd never gets an address and later writes go
        # to 0x00 (the I2C general-call address) instead.
        echo "!! $SHT31_ADDR is claimed by a kernel driver (i2cdetect shows UU)." >&2
        echo "   Probably dtoverlay=i2c-sensor,sht3x in /boot/firmware/config.txt;" >&2
        echo "   remove it and reboot. Raw I2C and the hwmon driver can't share the device." >&2
    elif grep -Eq '^40:.*[[:space:]]44([[:space:]]|$)' <<<"$probe"; then
        echo "   SHT31 answers at $SHT31_ADDR on bus $I2C_BUS"
    else
        echo "!! Nothing answers at $SHT31_ADDR on bus $I2C_BUS." >&2
        echo "   Power the Pi down and check the wiring against CLAUDE.md -> GPIO wiring:" >&2
        echo "   SDA pin 3, SCL pin 5, VCC pin 1 (3.3 V, never 5 V), GND pin 6." >&2
        echo "   Running anyway, so you can see how the app reports it." >&2
    fi
fi

# ---------------------------------------------------------------------------
# Pick the right DRM device. See S1's run.sh for the full story: the Pi 4 has
# two /dev/dri nodes (v3d and vc4) in no guaranteed order, and opening the
# render-only one gives a silent black screen. Only the display node has
# connector entries in sysfs.
# ---------------------------------------------------------------------------
find_display_card() {
    local dev name
    for dev in /dev/dri/card*; do
        [[ -e "$dev" ]] || continue
        name="$(basename "$dev")"
        if compgen -G "/sys/class/drm/${name}-*" >/dev/null; then
            echo "$dev"
            return 0
        fi
    done
    return 1
}

# ---------------------------------------------------------------------------
# Run
# ---------------------------------------------------------------------------
# eglfs is the point on the Pi, but respect an override so the same script can
# be sanity-checked elsewhere (QT_QPA_PLATFORM=wayland ./run.sh).
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-eglfs}"

if [[ "$QT_QPA_PLATFORM" == eglfs* ]]; then
    if CARD="$(find_display_card)"; then
        echo ">> display DRM node: $CARD"
        KMS_CONFIG="$BUILD_DIR/kms.json"
        printf '{ "device": "%s" }\n' "$CARD" > "$KMS_CONFIG"
        export QT_QPA_EGLFS_KMS_CONFIG="$KMS_CONFIG"
    else
        echo ">> could not identify a DRM display node; letting Qt choose" >&2
    fi
fi

echo ">> running: $APP ${APP_ARGS[*]-}"
echo
exec "$APP" "${APP_ARGS[@]+"${APP_ARGS[@]}"}"
