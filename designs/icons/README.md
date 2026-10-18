# Icon options

**Status: under review, nothing decided yet.** Collected October 2026 alongside the UI
sketch in `../ui-sketch/`. The deciding test is the real panel behind the real film. The
"film" images here come from a rough on-screen simulation (display at ~50 %, blended over a
dim reflection), not from measurements.

## What's in this folder

| File | Contents |
|---|---|
| `icon-sets-vs-mirror-film.png` | Lucide (white, and two-tone), Meteocons flat and fill, Fluent Emoji flat. Shown on black and through the film simulation. |
| `meteocons-wmo-subset.png` | The 22 Meteocons icons from the WMO mapping below, in all four styles, on black. |
| `meteocons-wmo-subset-film.png` | The same 22 icons through the film simulation. |
| `meteocons/<style>/*.svg` | Those 22 icons as plain SVG files (fill, flat, line, monochrome), plus `LICENSE` (MIT). |
| `get-meteocons.sh` | Re-fetches them with curl + tar, no JavaScript tooling, pinned to version 0.1.0. `FORMAT=lottie bash get-meteocons.sh` gets the animated Lottie versions and `FORMAT=svg` the animated SVGs, each into `meteocons-<format>/`. `ICONS="rain snow"` picks other icons. |

## Sources

"Checked" means the licence and the counts were read from the package itself in October 2026.
"Not re-checked" entries come from memory, so confirm them before relying on them.

### Single-colour (tint them to any colour in Qt)

| Library | Licence | Look | Relevant icons | Get it | |
|---|---|---|---|---|---|
| **Lucide** | ISC | Rounded strokes on a 24 grid, ~2,100 icons | sun, moon, cloud-sun/-moon, cloud-drizzle/-rain/-snow/-hail/-lightning/-fog, wind, bus, tram-front, train-front, footprints, triangle-alert, thermometer | [lucide.dev](https://lucide.dev) (stroke width and colour adjustable before download), npm `lucide-static` | checked (v1.59.0) |
| **Tabler Icons** | MIT | Same family as Lucide; 5,184 outline + 1,054 filled | walk, bus, bus-stop, train, cloud-storm, mist, haze, temperature | [tabler.io/icons](https://tabler.io/icons), npm `@tabler/icons` | checked (v3.49.0) |
| **Phosphor** | MIT | 1,512 icons in 6 weights: thin, light, regular, **bold**, fill, duotone | person-simple-walk, bus, train, cloud-*, warning | [phosphoricons.com](https://phosphoricons.com), npm `@phosphor-icons/core` | checked (v2.1.1) |
| **Material Symbols** | Apache 2.0 | Google's icons. MUI icons are these, wrapped as React components | broad | [fonts.google.com/icons](https://fonts.google.com/icons) (SVG download) | not re-checked |

### Multi-colour

| Library | Licence | Look | Coverage | Get it | |
|---|---|---|---|---|---|
| **Meteocons** | MIT | Weather only. 519 icons per style in fill, flat, line and monochrome; static, animated or Lottie | Every Open-Meteo WMO code, with day and night versions | [meteocons.com](https://meteocons.com), [GitHub](https://github.com/basmilius/meteocons), CDN, npm `@meteocons/svg-static` | checked (svg-static 0.1.0) |
| **Fluent Emoji** (Microsoft) | MIT | Flat, Color and High Contrast styles as SVG; the 3D style is PNG | Weather **and** transit: bus, tram, metro, person walking, warning | [github.com/microsoft/fluentui-emoji](https://github.com/microsoft/fluentui-emoji) | checked (LICENSE) |
| Twemoji | CC BY 4.0 (credit required) | Flat emoji; the maintained fork is `jdecked/twemoji` | weather + transit | GitHub | not re-checked |
| OpenMoji | CC BY-SA 4.0 (derived work must use the same licence) | Outlined emoji | weather + transit | openmoji.org | not re-checked |
| Noto Emoji | Apache 2.0 | Google's emoji | weather + transit | `googlefonts/noto-emoji` | not re-checked |

Left out: Erik Flowers' *Weather Icons* (single colour, unmaintained since ~2015).

**Animated Meteocons are in scope** since PLAN.md §2 was changed on 2026-10-18. Get them with
`FORMAT=lottie bash get-meteocons.sh` (or `FORMAT=svg`). What Qt 6.8 can play is in PLAN.md §2,
*Animated icons on the Pi's Qt 6.8*. In short: `LottieAnimation` is the realistic route, but
masks are unsupported (14/22 icons in line, 7/22 in fill use them); `QSvgRenderer` plays only
SMIL transforms and colours; `VectorImage` animation needs Qt 6.10.

## What the mirror film does (from the simulations)

- **Survives:** light, bright colours (white, pale blue, yellow). Line-weight outlines survive
  when they're thick enough.
- **Disappears:** dark saturated colours and greys. In Meteocons that's the raindrop blue
  `#0A5AD4` and the storm-cloud greys `#94A3B8` / `#64748B` (line) or `#B0BCCD` / `#7C8CA2`
  (flat). Drizzle dots are barely visible.
- **Large pale fills (Meteocons fill/flat clouds, Fluent sun and clouds) become glowing
  patches.** They let a lot of backlight through, which weakens the mirror effect.
- **Colour clash:** the Meteocons sun and lightning yellow `#F8AF18` is almost the same as the
  sketch's "hurry"/warning amber `#FFB020`. One of them has to move, either the UI amber
  toward orange-red or the icon yellow toward a paler lemon.
- **Line style ≈ the "two-tone" idea:** white outlines with colour only on the sun, moon, rain
  and lightning. It's the closest Meteocons style to the sketch.

## Meteocons notes

**Without JavaScript.** An npm package is just a `.tgz` on the registry. `get-meteocons.sh`
downloads it with curl and copies the icons out. For single files there's the official CDN:

```
https://cdn.meteocons.com/{version}/svg-static/{style}/{icon}.svg
https://cdn.meteocons.com/latest/svg-static/fill/clear-day.svg   # example
```

Their docs say to pin a version in production because `latest` "may change without notice".
Full releases stay on the CDN permanently, and pre-releases are removed three months after the
next full release. Good for downloading; see *Bundling* below for using it at runtime.

**Padding.** The icons use a 128-unit viewBox. In this 22-icon subset all drawn content lies
within 16–112 on both axes (measured). Changing the viewBox to `16 16 96 96` draws them a third
larger at the same pixel size, without clipping. That's only checked for these 22; re-measure
if you add icons.

**Stroke thickness.** The line style's strokes are 4 units of 128. At the sketch's 52 px
forecast size that's about 1.6 px (about 2.2 px with the viewBox crop): a hairline, which the
film rules forbid. Options: draw the icons larger, or raise `stroke-width="4"` to 6 with `sed`.
The rain strokes in fill and flat are the same thickness.

**Recolouring is easy.** The colours are flat hex values (gradients only in fill), so a `sed`
on one value changes it everywhere, e.g. `#0A5AD4` → a light blue such as `#7FD0FF`.

**SVG features they use, compared with Qt SVG:**

| Style | Uses |
|---|---|
| fill | `clipPath`, `linearGradient`, one `mask` |
| flat, line, monochrome | `clipPath`, `mask` |

Qt SVG supports the static parts of SVG 1.2 Tiny, which include gradients. As of Qt 6.7 it
also supports `mask`, `symbol`, `marker`, `pattern` and `filter`, and the Pi has 6.8.2.
`clipPath` is **not** in Qt's documented list. In these files it only clips to the full
128×128 canvas, so ignoring it should be harmless. Render a few on the Pi to confirm before
committing to a style.

**Monochrome uses `currentColor`.** Displayed untinted it renders black, which is invisible
on the mirror. Use it only with a tint (`icon.color` / `IconImage`, see below).

## Suggested WMO → Meteocons mapping

Open-Meteo's `weather_code`, with `is_day` (available in both `current` and `hourly`) choosing
between the day and night icons. ≈ marks a stand-in: Meteocons has no exact icon for that.

| WMO | Meaning (Open-Meteo) | Day | Night |
|---|---|---|---|
| 0 | Clear sky | `clear-day` | `clear-night` |
| 1 | Mainly clear | `mostly-clear-day` | `mostly-clear-night` |
| 2 | Partly cloudy | `partly-cloudy-day` | `partly-cloudy-night` |
| 3 | Overcast | `overcast` | `overcast` |
| 45, 48 | Fog, depositing rime fog | `fog-day` | `fog-night` |
| 51, 53, 55 | Drizzle (light / moderate / dense) | `drizzle` | `drizzle` |
| 56, 57 | Freezing drizzle | `sleet` ≈ | `sleet` ≈ |
| 61, 63, 65 | Rain (slight / moderate / heavy) | `rain` | `rain` |
| 66, 67 | Freezing rain | `sleet` ≈ | `sleet` ≈ |
| 71, 73, 75 | Snowfall | `snow` | `snow` |
| 77 | Snow grains | `snow` ≈ | `snow` ≈ |
| 80, 81, 82 | Rain showers | `partly-cloudy-day-rain` | `partly-cloudy-night-rain` |
| 85, 86 | Snow showers | `partly-cloudy-day-snow` | `partly-cloudy-night-snow` |
| 95 | Thunderstorm | `thunderstorms-day-rain` | `thunderstorms-night-rain` |
| 97 | Heavy thunderstorm | `thunderstorms-extreme-rain` | `thunderstorms-extreme-rain` |
| 96, 99 | Thunderstorm with hail | `thunderstorms-hail` | `thunderstorms-hail` |
| — | Strong wind (from `wind_gusts_10m`, not a WMO code) | `wind` | `wind` |

Open-Meteo's footnote says codes 96 and 99 only come from models with an explicit hail
forecast, such as DWD ICON (the model PLAN.md uses). Other models report 95 and 97 instead.

## Using icons in Qt

- **Draw at the final size:** `Image { source: "qrc:/icons/rain.svg"; sourceSize: Qt.size(52, 52) }`.
  Without `sourceSize`, Qt draws the SVG at its own size and scales it up, which looks blurry.
- **Tinting single-colour icons:** the `icon.*` property of Qt Quick Controls (`AbstractButton`,
  `Action`) does this with `icon.color`. Outside buttons, `IconImage` from
  `QtQuick.Controls.impl` has a `color` property, but `.impl` isn't public API.
- **Keeping a multi-colour icon's colours** inside a Control: `icon.color: "transparent"`.
  Otherwise the style's text colour flattens it to one colour. A plain `Image` never tints.

## Bundling vs. loading from the CDN at runtime

Both work. The internet being down kills the live data either way, and the Pi is now on
Ethernet. Reasons to still bundle:

- PLAN.md's data-flow rules keep **last-good data on disk** and show it with a stale badge,
  so with no internet the mirror still shows weather and departures. Bundled icons keep
  working in that state; CDN icons would be the one part missing.
- **Boot and network blips:** an `Image` whose URL fails (network not up yet, DNS hiccup)
  goes to `Image.Error`. As far as I know it doesn't retry by itself, so you'd need retry
  logic for icons too.
- **Wake reveal:** PLAN.md wants the first frame after the display wakes to be the finished
  screen. Icons that are already in the app are there immediately.
- **Size:** all four styles of the 22-icon subset are about half a megabyte; one style is
  a fraction of that.

## To decide (behind the real film)

1. Weather style: Meteocons **line** (recoloured rain, thicker strokes) vs. **flat** vs. Lucide two-tone.
2. Amber clash: change the UI amber or the icon yellow.
3. Forecast icon size: 52 px is probably too small for Meteocons, even with the viewBox crop.
4. UI and transit icons (walk, warning, mode pictograms): Lucide or Tabler, in white.

Sources:
[Qt SVG extended features](https://doc.qt.io/qt-6/svgextensions.html) ·
[Icons in Qt Quick Controls](https://doc.qt.io/qt-6/qtquickcontrols-icons.html) ·
[Vector graphics in Qt 6.8](https://www.qt.io/blog/vector-graphics-in-qt-6.8) ·
[Meteocons CDN docs](https://meteocons.com/docs/cdn) ·
[Open-Meteo API docs (WMO codes, is_day)](https://open-meteo.com/en/docs)
