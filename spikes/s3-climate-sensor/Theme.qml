pragma Singleton

import QtQuick

// ---------------------------------------------------------------------------
// Design tokens, from designs/ui-sketch (colours, Barlow) and designs/icons
// (light accent colours survive the mirror film, dark saturated ones vanish).
// Film rules: pure black, near-white text, no mid-greys, nothing hairline.
// ---------------------------------------------------------------------------
QtObject {
    readonly property color background: "#000000"
    readonly property color text: "#f5f5f5"
    readonly property color warn: "#ffb020"          // stale / error only
    readonly property color temperature: "#ff8a70"   // light coral: mercury, temperature chart
    readonly property color humidity: "#7fd0ff"      // the light blue designs/icons suggests for water

    // Icon line width. 10 px on a 1:1 panel is well clear of "hairline".
    readonly property int stroke: 10

    // Barlow from designs/ui-sketch/fonts, as woff2. Reading woff2 needs a
    // FreeType built with brotli; if this Qt's isn't, the loaders fail, the
    // names stay empty and Text falls back to the default font -- DejaVu Sans
    // on the Pi, which also has a Book and a Bold weight.
    readonly property FontLoader medium: FontLoader { source: "fonts/barlow-latin-500-normal.woff2" }
    readonly property FontLoader semiBold: FontLoader { source: "fonts/barlow-latin-600-normal.woff2" }
    readonly property string textFamily: medium.status === FontLoader.Ready ? medium.name : ""
    readonly property string strongFamily: semiBold.status === FontLoader.Ready ? semiBold.name : ""
}
