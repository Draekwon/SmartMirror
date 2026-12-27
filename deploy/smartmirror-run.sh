#!/usr/bin/env bash
#
# Starts the SmartMirror app with the checks and the display setup it needs.
# One script for both ways to run it:
#
#   - Deployed: pi-build.sh packs it as SmartMirror-pi/smartmirror-run. It
#     starts the binary in its own folder:
#       ~/SmartMirror-pi/smartmirror-run
#   - From the repo: Application/run.sh builds, then calls this script with
#     SMARTMIRROR_APP set to the binary it built.
#
# Arguments go straight to the app, e.g. --rotate 90 if the picture is upside
# down on the panel; --help lists them. Ctrl-C quits.
#
# An explicit QT_QPA_PLATFORM wins over the eglfs default on the Pi.

set -euo pipefail

HERE="$(dirname "$(readlink -f "$0")")"
APP="${SMARTMIRROR_APP:-$HERE/smartmirror}"
APP_DIR="$(dirname "$APP")"

# The same test main.cpp uses: the kernel publishes the board name from the
# device tree, and x86 desktops have none.
ON_PI=0
if [[ -r /proc/device-tree/model ]] && tr -d '\0' </proc/device-tree/model | grep -q '^Raspberry Pi'; then
    ON_PI=1
fi

warn() { echo "!! $1" >&2; shift; for line in "$@"; do echo "   $line" >&2; done; }

[[ -x "$APP" ]] || { warn "$APP is missing or not executable"; exit 1; }

# A library the binary needs but this system doesn't have. The loader would
# only name the first one.
missing="$(ldd "$APP" 2>/dev/null | awk '/not found/ { print $1 }' | tr '\n' ' ' || true)"
if [[ -n "$missing" ]]; then
    hint="Install the packages that contain them."
    [[ -e "$HERE/packages.txt" ]] && hint="sudo apt install \$(cat $HERE/packages.txt)"
    warn "Missing libraries: ${missing% }" "$hint"
    exit 1
fi

# ---------------------------------------------------------------------------
# Preflight (Pi): fail with something actionable rather than a black screen.
# ---------------------------------------------------------------------------
if (( ON_PI )); then
    # Debian's multiarch Qt: /usr/lib/aarch64-linux-gnu/qt6 on the Pi.
    QT_LIB_DIR=""
    for dir in /usr/lib/*/qt6; do
        if [[ -d "$dir" ]]; then
            QT_LIB_DIR="$dir"
            break
        fi
    done

    if [[ -n "$QT_LIB_DIR" && ! -e "$QT_LIB_DIR/plugins/platforms/libqeglfs.so" ]]; then
        warn "No eglfs platform plugin in $QT_LIB_DIR/plugins/platforms" \
             "Without it Qt cannot render without a desktop. Try:" \
             "  sudo apt install libqt6opengl6"
        exit 1
    fi

    # The UI's icons are Qt Quick Shapes. Without the module the app
    # still starts, but the UI fails to load with "module QtQuick.Shapes is not
    # installed".
    if [[ -n "$QT_LIB_DIR" && ! -d "$QT_LIB_DIR/qml/QtQuick/Shapes" ]]; then
        warn "QtQuick.Shapes is not installed; the UI won't load without it." \
             "  sudo apt install qml6-module-qtquick-shapes"
        exit 1
    fi

    # /dev/dri and /dev/i2c-* are group-gated. Missing groups look like a
    # cryptic EGL failure or EACCES from the sensor, so check up front.
    for grp in video render i2c; do
        if ! id -nG | tr ' ' '\n' | grep -qx "$grp"; then
            warn "You are not in the '$grp' group." \
                 "sudo usermod -aG $grp $USER   (then log out and back in)"
        fi
    done

    # Only one process can be DRM master. A spike (or later the systemd
    # service) still holding the display gives a black screen here.
    # -f matches the command line: -x would only see the kernel's 15-character
    # process name, and "s3-climate-sensor" is longer than that.
    for other in smartmirror s1-display-power s3-climate-sensor; do
        pids="$(pgrep -f -- "(^|/)${other}( |\$)" | tr '\n' ' ' || true)"
        if [[ -n "$pids" ]]; then
            warn "'$other' is already running and holds the display." \
                 "Stop it first: Ctrl-C in its session, or kill ${pids% }"
        fi
    done
fi

# ---------------------------------------------------------------------------
# Preflight (Pi, sensor). Warnings only: the app runs either way and logs the
# sensor error itself.
#
# CMainController hard-codes /dev/i2c-1 and 0x44 (the Grove board's address)
# for now, so that's what is probed.
# ---------------------------------------------------------------------------
if (( ON_PI )); then
    I2CDETECT="$(command -v i2cdetect || echo /usr/sbin/i2cdetect)"

    if [[ ! -e /dev/i2c-1 ]]; then
        warn "/dev/i2c-1 does not exist -- I2C is not enabled." \
             "sudo raspi-config  ->  Interface Options  ->  I2C, then reboot"
    elif [[ -x "$I2CDETECT" ]]; then
        # Probes only 0x44, with an SMBus quick write: START, address, STOP.
        # The SHT3x ACKs it and does nothing.
        probe="$("$I2CDETECT" -y 1 0x44 0x44 2>&1 || true)"
        if grep -q 'UU' <<<"$probe"; then
            warn "0x44 is claimed by a kernel driver (i2cdetect shows UU)." \
                 "Probably dtoverlay=i2c-sensor,sht3x in /boot/firmware/config.txt;" \
                 "remove it and reboot. Raw I2C and the hwmon driver can't share the device."
        elif grep -Eq '^40:.*[[:space:]]44([[:space:]]|$)' <<<"$probe"; then
            echo ">> SHT3x answers at 0x44 on /dev/i2c-1"
        else
            warn "Nothing answers at 0x44 on /dev/i2c-1; the app will log sensor errors." \
                 "Power the Pi down and check the wiring against CLAUDE.md -> GPIO wiring."
        fi
    fi
fi

# ---------------------------------------------------------------------------
# Display setup
# ---------------------------------------------------------------------------
# eglfs on the Pi; a normal window anywhere else. An explicit QT_QPA_PLATFORM
# wins either way.
if (( ON_PI )); then
    export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-eglfs}"
fi

# Pick the right DRM device. The Pi 4 exposes two /dev/dri nodes, v3d (render
# only) and vc4 (display), in no guaranteed order; opening the render-only one
# gives a silent black screen. Only the display node has connector entries in
# sysfs, /sys/class/drm/<card>-<connector>. Full story in S1's run.sh.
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

if [[ "${QT_QPA_PLATFORM:-}" == eglfs* ]]; then
    # eglfs draws a mouse cursor as soon as udev reports any device with a
    # mouse interface (a keyboard receiver can count). A mirror never wants one.
    export QT_QPA_EGLFS_HIDECURSOR=1

    # Without it the panel may stay dark after a DPMS off / on (spike S1).
    # Nothing blanks the display yet, but DisplayPowerLib will.
    export QT_QPA_EGLFS_ALWAYS_SET_MODE=1

    if CARD="$(find_display_card)"; then
        echo ">> display DRM node: $CARD"
        # Only "device" is pinned; outputs are left to Qt, whose naming differs
        # from sysfs -- guessing it wrong would be another silent black screen.
        KMS_CONFIG="$APP_DIR/kms.json"
        printf '{ "device": "%s" }\n' "$CARD" > "$KMS_CONFIG"
        export QT_QPA_EGLFS_KMS_CONFIG="$KMS_CONFIG"
    else
        warn "Could not identify a DRM display node; letting Qt choose." \
             "If the screen stays black, re-run with QT_LOGGING_RULES='qt.qpa.*=true'."
    fi
fi

# ---------------------------------------------------------------------------
# Run
# ---------------------------------------------------------------------------
echo ">> platform: ${QT_QPA_PLATFORM:-Qt default}"
echo ">> running: $APP $*"
echo
exec "$APP" "$@"
