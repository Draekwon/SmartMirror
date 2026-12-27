#!/usr/bin/env bash
#
# Builds SmartMirror for the Raspberry Pi on the desktop and packs it for the
# Pi. Modelled on MitoApp's pi-build.sh and sharing its box.
#
# The build runs in the distrobox "pi-build": Debian Trixie arm64, emulated
# through qemu-user-static. The compiler in there is an ARM program too, the
# same GCC and Qt 6.8.2 packages as on the Pi, so this needs no cross-compiler
# and no sysroot -- it is just slow. The script creates the box if there is
# none and installs the packages it lacks.
#
#   ./pi-build.sh
#
# Result, in build-pi/ (ignored by git):
#   SmartMirror-pi/         smartmirror, smartmirror-run, packages.txt
#   SmartMirror-pi.tar.gz   the same folder as one file, to copy to the Pi
#
# On the Pi, unpack it over the old folder. Don't delete that first: the app
# keeps its settings.json in there. The archive never contains one, because the
# folder is filled from scratch by "cmake --install" and the app never runs in
# it. Qt isn't in the archive either; packages.txt lists what the Pi needs.

set -euo pipefail

BOX=pi-build
NAME=SmartMirror-pi
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$REPO/build-pi"
BUILD="$OUT/build"
STAGE="$OUT/$NAME"

BUILD_PACKAGES=(
    build-essential
    cmake
    ninja-build
    qt6-base-dev
    qt6-declarative-dev
    qt6-declarative-dev-tools
)
# What the app needs at run time and packages.txt can't work out by itself (see
# below). DejaVu is the fallback for characters the built-in Barlow lacks:
# Raspberry Pi OS Lite has no fonts at all. ca-certificates: without them every
# HTTPS request (weather) fails.
RUNTIME_PACKAGES=(
    ca-certificates
    fonts-dejavu-core
    qml6-module-qtquick
    qml6-module-qtquick-shapes
)

# ---------------------------------------------------------------------------
# Inside the box. The script calls itself there, see the end.
# ---------------------------------------------------------------------------
if [[ "${1:-}" == "--inside-box" ]]; then
    # Only the box's own programs: the desktop's PATH (Qt's CMake, Homebrew)
    # has x86 programs in it.
    export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

    # One job per 1 GB of free memory, at most one per CPU thread.
    jobs=$(( $(awk '/^MemAvailable:/ { print $2 }' /proc/meminfo) / 1000000 ))
    (( jobs >= 1 )) || jobs=1
    (( jobs <= $(nproc) )) || jobs=$(nproc)

    cmake -S "$REPO" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build "$BUILD" -j "$jobs"

    rm -rf "$STAGE"
    cmake --install "$BUILD" --prefix "$STAGE" --strip
    install -m 755 "$REPO/deploy/smartmirror-run.sh" "$STAGE/smartmirror-run"

    # Does it start? Without a screen, in a copy, because the app creates its
    # settings.json next to itself. --screenshot fails if the UI didn't load.
    echo ">> checking that the app starts"
    scratch="$(mktemp -d)"
    trap 'rm -rf "$scratch"' EXIT
    cp "$STAGE/smartmirror" "$scratch/"
    if ! QT_QPA_PLATFORM=offscreen timeout 120 \
         "$scratch/smartmirror" --screenshot "$scratch/frame.png" >"$scratch/log" 2>&1; then
        cat "$scratch/log" >&2
        echo "!! The app didn't start in the box, nothing was packed." >&2
        exit 1
    fi

    # packages.txt: the packages of the libraries the binary links directly and
    # of the QML modules its files import, plus RUNTIME_PACKAGES. apt adds what
    # those need themselves.
    # owners: reads file paths, prints the packages they belong to.
    owners() { xargs -r dpkg -S | grep -v '^diversion' | sed 's/: \/.*//; s/:[a-z0-9]*//g' | tr ',' '\n' | tr -d ' '; }
    qml_dir="/usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)/qt6/qml"
    linked="$(ldd "$STAGE/smartmirror")"
    {
        readelf -d "$STAGE/smartmirror" | sed -n 's/.*(NEEDED).*\[\(.*\)\]$/\1/p' | while read -r library; do
            awk -v library="$library" '$1 == library && $2 == "=>" { print $3 }' <<<"$linked"
        done | xargs -r realpath | owners
        /usr/lib/qt6/libexec/qmlimportscanner -rootPath "$REPO/Application/src/UI/qml" -importPath "$qml_dir" \
            | sed -n 's/^ *"path": "\(.*\)",\{0,1\}$/\1/p' | grep "^$qml_dir/" | sed 's|$|/qmldir|' | owners
        printf '%s\n' "${RUNTIME_PACKAGES[@]}"
    } | sort -u > "$STAGE/packages.txt"
    exit 0
fi

# ---------------------------------------------------------------------------
# On the desktop
# ---------------------------------------------------------------------------
start=$SECONDS
for tool in distrobox podman; do
    command -v "$tool" >/dev/null || { echo "pi-build.sh needs $tool." >&2; exit 1; }
done

if ! podman container exists "$BOX"; then
    echo ">> creating the arm64 distrobox '$BOX'"
    distrobox create --yes --name "$BOX" --image docker.io/library/debian:trixie --additional-flags "--platform linux/arm64"
fi
# The first start of a new box sets it up, which takes a few minutes.
distrobox enter "$BOX" -- true
if [[ "$(podman exec "$BOX" uname -m)" != aarch64 ]]; then
    echo "The distrobox '$BOX' isn't an arm64 box." >&2
    exit 1
fi

# Missing packages, installed as root through podman: sudo can't work in the
# box (Fedora registers the emulation without the flag set-user-ID needs).
installed="$(podman exec "$BOX" dpkg-query -W -f '${db:Status-Status} ${Package}\n' | awk '$1 == "installed" { print $2 }')"
missing=()
for package in "${BUILD_PACKAGES[@]}" "${RUNTIME_PACKAGES[@]}"; do
    grep -qxF "$package" <<<"$installed" || missing+=("$package")
done
if (( ${#missing[@]} )); then
    echo ">> installing in the box: ${missing[*]}"
    podman exec --user root -e DEBIAN_FRONTEND=noninteractive "$BOX" \
        sh -c 'apt-get update && apt-get install -y "$@"' sh "${missing[@]}"
fi

distrobox enter "$BOX" -- bash "$REPO/pi-build.sh" --inside-box

tar -C "$OUT" -czf "$OUT/$NAME.tar.gz" "$NAME"
echo
echo ">> done in $(( (SECONDS - start + 59) / 60 )) min: build-pi/$NAME.tar.gz ($(du -h "$OUT/$NAME.tar.gz" | cut -f1))"
cat <<EOT

Copy it to the Pi and unpack it over the old version (settings.json stays):
  scp build-pi/$NAME.tar.gz pi:
  ssh pi tar xzf $NAME.tar.gz

Start it there (Ctrl-C quits):
  ssh -t pi $NAME/smartmirror-run
EOT
