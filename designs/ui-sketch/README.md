# UI sketch: portrait layout (Oct 2026)

The first visual pass at the 1080×1920 portrait layout from `PLAN.md` §2.
It's a sketch, not a spec: type sizes and greys get their final values on the
device, behind the actual mirror film (milestone M6).

## Files

| File | What it is |
|---|---|
| `ui-sketch.html` | Open in any browser; works offline. Has switchers for scenario (work morning / home evening), view (clean / zones / through film) and accent colour. |
| `png/01-work-morning.png` | Normal awake state, work mode. |
| `png/02-home-evening-degraded.png` | Home mode with transit data 6 min old, SoC above the warn threshold, and the warnings area full (paged, "1 / 2"). |
| `png/03-layout-zones.png` | Same screen with the §2 zone budget outlined: 40 / 260 / 160 / 210 / 80 / 780 / 200, with 26 px top/bottom padding and 23 px gaps making up 1920. |
| `png/04-through-film-rough-sim.png` | Rough simulation: display at about 50 % blended over a dim hallway reflection. Only a rough guide, not a measurement. |
| `fonts/` | Barlow and Barlow Semi Condensed (SIL OFL 1.1) as woff2, used only by the HTML. For the Qt app, bundle the TTFs instead. |

`ui-sketch.html` URL parameters: `?scenario=Home%20evening&view=Zones&bare=1`
(`bare=1` hides the toolbar and renders at 1:1, which is how the PNGs were made).

## Taken from PLAN.md / CLAUDE.md

- Zone order and heights; 2 departure rows per stop; stop card = 44 px header + 2 × 66 px rows; stable card order.
- The Next Best bar is the one accent-coloured element.
- The warnings area has a fixed height and is always reserved (it stays empty when there are no warnings).
- Reachability: `hurry` (< 2 min slack) shows the countdown in amber; delay suffix (`+2`) in amber.
- The status bar holds health dots, the update age and SoC temperature as `46° (max 52° today)`, turning amber above `warnTempC`.
- Mirror-film rules: pure black, near-white text, weight ≥ 500, no hairlines, no subtle opacity.

## Sketch choices (open to change)

- **Font:** Barlow. It has a transit-sign feel, a real 500 weight and tabular figures. Destinations use the Semi Condensed cut. Remember Risk 3: bundle the font.
- **Accent:** cyan `#66D9FF`, chosen so it can't be confused with amber "hurry".
- **Line badge colours** are rough versions of BVG's U blue, S green and bus purple, not official values.
- **Secondary grey** `#CFCFCF` is the closest thing to a mid-grey on the screen. Check it behind the film first. If it fades, make it near-white and rely on size alone.
- **Stops, lines and walk times** are stand-ins built from the PLAN.md examples. The real ones are still an open item.

## Design tokens (starting values for `Theme.qml`)

**Colour**

| Token | Value | Used for |
|---|---|---|
| background | `#000000` | everything |
| text | `#F5F5F5` | primary text, icons |
| textSecondary | `#CFCFCF` | date, labels, platform, status bar |
| accent | `#66D9FF` | Next Best bar |
| warn | `#FFB020` | hurry countdown, delay, stale, SoC warn |
| critical | `#FF5A4E` | SoC critical / throttled (not shown in the sketch) |
| lineU / lineS / lineBus | `#2F6FB8` / `#0E7F43` / `#9C2F86` | line badges, mode pictograms |

**Type (px, weight 500 unless noted)**

| Element | Size |
|---|---|
| Clock | 244 (line box 196) |
| Date · mode line | 46 |
| Climate temperature | 124; label caps 24 / 600 / +3 tracking; humidity 40 + 24 |
| Forecast | header 32; hour 28; temp 40; precip 24; icon 52 |
| Next Best | destination 44; "leave in" 32; minutes 52 / 600 |
| Stop header | label 32 / 600; walk 26; pictogram 38 |
| Departure row | badge 96×50 (radius 10) text 32 / 700; destination 42 Semi Condensed; platform 24; "in" 30; minutes 54 / 600; delay 32 / 600 |
| Warnings | tag 24 / 600 / +2 tracking; text 34; icon 44 |
| Status bar | 22; health dot 12 |

**Geometry**

| Token | Value |
|---|---|
| Page padding | 26 vertical, 48 horizontal |
| Zone gap | 23 |
| Stop card gap | 20 |
| Countdown column | 230 wide, right-aligned, with a fixed 52 px delay slot so minutes stay aligned |
| Border width (Next Best, stale badge) | 3 |
