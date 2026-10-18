#!/usr/bin/env bash
# Fetch Meteocons icons without any JavaScript tooling.
#
# An npm package is just a .tgz on the registry, so curl + tar is enough.
# Pinned to a fixed version so the icons never change underneath you.
# Copies only the icons listed below (the Open-Meteo WMO mapping from README.md)
# into ./meteocons/<style>/ (static SVG) or ./meteocons-<format>/<style>/, plus the MIT licence.
#
# Usage (from designs/icons/; output always lands next to this script):
#   bash get-meteocons.sh                      # static SVGs (default)
#   FORMAT=lottie bash get-meteocons.sh        # animated, Lottie JSON (Qt: LottieAnimation)
#   FORMAT=svg bash get-meteocons.sh           # animated SVG (SMIL)
#   ICONS="rain snow" bash get-meteocons.sh    # a different icon selection
set -euo pipefail

VERSION="0.1.0"
FORMAT="${FORMAT:-svg-static}"
case "$FORMAT" in
  svg-static|svg) EXT=svg ;;
  lottie)         EXT=json ;;
  *) echo "FORMAT must be svg-static, svg or lottie" >&2; exit 1 ;;
esac
URL="https://registry.npmjs.org/@meteocons/${FORMAT}/-/${FORMAT}-${VERSION}.tgz"
STYLES=(fill flat line monochrome)
DEFAULT_ICONS="
  clear-day clear-night
  mostly-clear-day mostly-clear-night
  partly-cloudy-day partly-cloudy-night
  overcast
  fog-day fog-night
  drizzle sleet rain snow
  partly-cloudy-day-rain partly-cloudy-night-rain
  partly-cloudy-day-snow partly-cloudy-night-snow
  thunderstorms-day-rain thunderstorms-night-rain thunderstorms-extreme-rain
  thunderstorms-hail
  wind
"
ICONS="${ICONS:-$DEFAULT_ICONS}"

HERE="$(cd "$(dirname "$0")" && pwd)"
if [ "$FORMAT" = svg-static ]; then DEST="$HERE/meteocons"; else DEST="$HERE/meteocons-$FORMAT"; fi
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

echo "Downloading @meteocons/${FORMAT} ${VERSION} ..."
curl -fsSL "$URL" | tar -xz -C "$TMP"      # unpacks to $TMP/package/

for style in "${STYLES[@]}"; do
  mkdir -p "$DEST/$style"
  for icon in $ICONS; do
    cp "$TMP/package/$style/$icon.$EXT" "$DEST/$style/$icon.$EXT"
  done
done
if [ -f "$TMP/package/LICENSE" ]; then
  cp "$TMP/package/LICENSE" "$DEST/LICENSE"
else
  echo "Note: this package ships no LICENSE file; its package.json says MIT (same as ./meteocons/LICENSE)."
fi

echo "Copied $(echo $ICONS | wc -w) icons x ${#STYLES[@]} styles to $DEST"
echo "The full set ($(ls "$TMP/package/fill" | grep -c "\.$EXT$") icons per style) was in the tarball; re-run with ICONS=... to pick others."
