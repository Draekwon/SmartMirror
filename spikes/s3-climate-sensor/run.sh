#!/usr/bin/env bash
#
# Build and run the S3 climate-sensor spike on the Raspberry Pi.
#
#   ./run.sh                 build, check the sensor, run on eglfs
#   ./run.sh --interval 2    ...measuring every 2 s instead of 5
#   ./run.sh --rotate 90     ...if the text is upside down (panel turned the other way)
#   ./run.sh --address 0x45  ...for a breakout with the ADDR pin tied high
#   ./run.sh --bus /dev/i2c-3   ...for a sensor on a different bus
#   ./run.sh --no-build      skip the build, just run
#   ./run.sh --clean         delete the build dir first
#
# Anything this script doesn't recognise is passed straight through to the app,
# so `./run.sh --help` shows the app's own options. --bus and --address are read
# here too, so the preflight probes the same place the app will. Ctrl-C quits.

set -euo pipefail

cd "$(dirname "$(readlink -f "$0")")"

# Arch in the name so a build dir is never reused across host and Pi -- CMake
# bakes absolute compiler paths into CMakeCache.txt and they do not travel.
BUILD_DIR="build-$(uname -m)"
APP="$BUILD_DIR/s3-climate-sensor"

# Defaults match the app's.
I2C_DEV=/dev/i2c-1
SHT3X_ADDR=0x44

DO_BUILD=1
APP_ARGS=()

while (( $# )); do
    case "$1" in
        --no-build)        DO_BUILD=0 ;;
        --clean)           rm -rf "$BUILD_DIR"; echo "removed $BUILD_DIR" ;;
        -b|--bus)          I2C_DEV="${2:?--bus needs a path}"; APP_ARGS+=("$1" "$2"); shift ;;
        --bus=*)           I2C_DEV="${1#*=}"; APP_ARGS+=("$1") ;;
        -a|--address)      SHT3X_ADDR="${2:?--address needs a value}"; APP_ARGS+=("$1" "$2"); shift ;;
        --address=*)       SHT3X_ADDR="${1#*=}"; APP_ARGS+=("$1") ;;
        *)                 APP_ARGS+=("$1") ;;
    esac
    shift
done

# i2cdetect wants the bus number, not the node. Only derivable from the usual
# /dev/i2c-N form; anything else skips the probe below.
I2C_BUS=""
[[ "$I2C_DEV" =~ ^/dev/i2c-([0-9]+)$ ]] && I2C_BUS="${BASH_REMATCH[1]}"

# i2cdetect prints a grid: row "40:" holds 0x40-0x4f, and each cell is the
# address in lowercase hex without the 0x. printf normalises whatever form was
# given (0x45, 0X45, 69); a value it can't parse is left for the app to reject.
ADDR_HEX="$(printf '%02x' "$SHT3X_ADDR" 2>/dev/null)" || ADDR_HEX=""
ADDR_ROW="${ADDR_HEX:0:1}0:"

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
echo ">> checking the SHT3x on $I2C_DEV @ $SHT3X_ADDR"

# i2cdetect lives in /usr/sbin, which isn't on a normal user's PATH on Debian.
I2CDETECT="$(command -v i2cdetect || echo /usr/sbin/i2cdetect)"

if [[ ! -e "$I2C_DEV" ]]; then
    echo "!! $I2C_DEV does not exist -- I2C is not enabled, or wrong --bus." >&2
    echo "   sudo raspi-config  ->  Interface Options  ->  I2C, then reboot" >&2
elif [[ ! -r "$I2C_DEV" || ! -w "$I2C_DEV" ]]; then
    echo "!! No read/write access to $I2C_DEV." >&2
    echo "   sudo usermod -aG i2c $USER   (then log out and back in)" >&2
elif [[ ! -x "$I2CDETECT" ]]; then
    echo "   (i2cdetect not found, skipping the bus probe -- sudo apt install i2c-tools)"
elif [[ -z "$I2C_BUS" || -z "$ADDR_HEX" ]]; then
    echo "   (can't derive an i2cdetect bus/address from '$I2C_DEV' / '$SHT3X_ADDR', skipping the probe)"
else
    # Probe only the one address, not the whole bus. For 0x44/0x45 i2cdetect
    # uses an SMBus "quick write": START, address, STOP, no data -- the SHT3x
    # ACKs it and does nothing.
    probe="$("$I2CDETECT" -y "$I2C_BUS" "0x$ADDR_HEX" "0x$ADDR_HEX" 2>&1 || true)"

    if grep -q 'UU' <<<"$probe"; then
        # UU = a kernel driver has bound this address. The library's
        # ioctl(I2C_SLAVE) then fails with EBUSY, and the app shows that as
        # "Failed to set I2C slave address: Device or resource busy".
        echo "!! 0x$ADDR_HEX is claimed by a kernel driver (i2cdetect shows UU)." >&2
        echo "   Probably dtoverlay=i2c-sensor,sht3x in /boot/firmware/config.txt;" >&2
        echo "   remove it and reboot. Raw I2C and the hwmon driver can't share the device." >&2
    elif grep -Eq "^${ADDR_ROW}.*[[:space:]]${ADDR_HEX}([[:space:]]|\$)" <<<"$probe"; then
        echo "   SHT3x answers at 0x$ADDR_HEX on bus $I2C_BUS"
    else
        echo "!! Nothing answers at 0x$ADDR_HEX on bus $I2C_BUS." >&2
        echo "   Power the Pi down and check the wiring against CLAUDE.md -> GPIO wiring:" >&2
        echo "   SDA pin 3, SCL pin 5, VCC pin 1 (3.3 V, never 5 V), GND pin 6." >&2
        echo "   Not a Grove board? Its ADDR pin may be tied high: try --address 0x45." >&2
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

# eglfs draws a mouse cursor as soon as udev reports any device with a mouse
# interface (a keyboard receiver can count). A mirror never wants one.
export QT_QPA_EGLFS_HIDECURSOR=1

if [[ "$QT_QPA_PLATFORM" == eglfs* ]]; then
    if CARD="$(find_display_card)"; then
        echo ">> display DRM node: $CARD"
        KMS_CONFIG="$BUILD_DIR/kms.json"
        printf '{ "device": "%s" }\n' "$CARD" > "$KMS_CONFIG"
        export QT_QPA_EGLFS_KMS_CONFIG="$KMS_CONFIG"
    else
        echo ">> could not identify a DRM display node; letting Qt choose" >&2
    fi

    # When the app ends (Ctrl-C or a crash), the text console takes the panel
    # back and lights it up. Switch it off again once the app is gone. That's
    # why the app isn't exec'd below: exec replaces this shell, so nothing after
    # it would ever run. Bash runs the EXIT trap after Ctrl-C too.
    trap 'echo 4 | sudo tee /sys/class/graphics/fb0/blank >/dev/null' EXIT
fi

echo ">> running: $APP ${APP_ARGS[*]-}"
echo
"$APP" "${APP_ARGS[@]+"${APP_ARGS[@]}"}"
