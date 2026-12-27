pragma Singleton

import QtQuick

// ---------------------------------------------------------------------------
// Design tokens. Starting values from designs/ui-sketch/README.md; the final
// type scale and greys get tuned on the device, behind the film (PLAN.md M6).
//
// Film rules (CLAUDE.md): pure black, near-white text, weight >= 500, no
// mid-greys, no hairlines, no subtle opacity, no soft gradients.
// ---------------------------------------------------------------------------
QtObject {
    // --- colour -------------------------------------------------------------
    readonly property color background: "#000000"
    readonly property color text: "#f5f5f5"
    // The closest thing to a mid-grey on screen. Check it behind the film
    // first; if it fades, make it near-white and rely on size alone.
    readonly property color textSecondary: "#cfcfcf"
    // The one accent-coloured element is the Next Best bar. Cyan so it can't
    // be confused with amber "hurry".
    readonly property color accent: "#66d9ff"
    readonly property color warn: "#ffb020"       // hurry, delay, stale, SoC warn
    readonly property color critical: "#ff5a4e"   // SoC critical / throttled, failing domain

    // Line badges and stop pictograms. Rough versions of BVG's colours, not
    // the official values. Text on them is always white, so the badge colour
    // only has to identify, not to survive the film.
    readonly property color lineSubway: "#2f6fb8"
    readonly property color lineSuburban: "#0e7f43"
    readonly property color lineBus: "#9c2f86"
    readonly property color lineTram: "#be1e2d"
    readonly property color lineRegional: "#be1e2d"

    // Product names (ProductName() in ViewHelpers.h) -> badge colour.
    function lineColor(product: string): color {
        switch (product) {
        case "subway":   return lineSubway;
        case "suburban": return lineSuburban;
        case "tram":     return lineTram;
        case "regional":
        case "express":  return lineRegional;
        default:         return lineBus;
        }
    }

    // 0 ok, 1 stale, 2 failing -> colour. Used for health dots, values, ages.
    function stateColor(state: int, normal: color): color {
        return state >= 2 ? critical : state === 1 ? warn : normal;
    }

    // --- geometry (1080 x 1920 canvas) --------------------------------------
    readonly property int canvasWidth: 1080
    readonly property int canvasHeight: 1920
    readonly property int pageVertical: 26
    readonly property int pageHorizontal: 48
    readonly property int zoneGap: 23
    readonly property int cardGap: 20
    readonly property int borderWidth: 3          // Next Best bar, stale badge

    // Zone heights from PLAN.md §2. With the padding and six gaps they add up
    // to exactly 1920, so nothing ever reflows.
    readonly property int statusBarHeight: 40
    readonly property int clockHeight: 260
    readonly property int climateHeight: 160
    readonly property int forecastHeight: 210
    readonly property int nextBestHeight: 80
    readonly property int boardHeight: 780
    readonly property int warningsHeight: 200

    // A card is 180 px: the 44 px header and two 66 px rows leave 4 px of air
    // below, and 4 x 180 + 3 x 20 fills the 780 px board exactly.
    readonly property int stopCardHeight: 180
    readonly property int stopHeaderHeight: 44
    readonly property int departureRowHeight: 66

    // --- motion (PLAN.md §2, "Animation language") --------------------------
    readonly property int durationFast: 150
    readonly property int durationMedium: 300
    readonly property int durationSleep: 600
    readonly property int revealStagger: 40
    readonly property int revealRise: 12
    readonly property int warningPageMs: 8000

    // --- fonts ---------------------------------------------------------------
    // Barlow, compiled in as woff2 from src/UI/fonts/, one level up from this
    // file. All three weights register under the family "Barlow";
    // font.weight picks the file. Reading woff2 needs FreeType with
    // brotli -- Trixie's libfreetype6 has it. If a loader fails, the family
    // stays empty and Text falls back to the default font (DejaVu Sans on the Pi).
    readonly property FontLoader barlowMedium: FontLoader { source: "../fonts/barlow-latin-500-normal.woff2" }
    readonly property FontLoader barlowSemiBold: FontLoader { source: "../fonts/barlow-latin-600-normal.woff2" }
    readonly property FontLoader barlowBold: FontLoader { source: "../fonts/barlow-latin-700-normal.woff2" }
    readonly property FontLoader barlowSemiCondensed: FontLoader { source: "../fonts/barlow-semi-condensed-latin-500-normal.woff2" }

    readonly property string family: barlowMedium.status === FontLoader.Ready ? barlowMedium.name : ""
    // Destinations: the semi-condensed cut fits longer names in the same width.
    readonly property string condensedFamily: barlowSemiCondensed.status === FontLoader.Ready
                                              ? barlowSemiCondensed.name : family
}
