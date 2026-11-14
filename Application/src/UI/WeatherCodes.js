.pragma library

// ---------------------------------------------------------------------------
// WMO weather code -> short condition text and icon. Presentation, so it lives
// in the UI (PLAN.md §4); the Flutter app keeps its own copy.
//
// Codes as Open-Meteo documents them. The icon choice follows the suggested
// mapping in designs/icons/README.md, collapsed onto the sketch's simple line
// icons below; ≈ marks a stand-in where there is no closer icon.
// ---------------------------------------------------------------------------

//            text               day icon      night icon
const CODES = {
    0:  ["Clear",             "sun",        "moon"],
    1:  ["Mostly clear",      "sun",        "moon"],
    2:  ["Partly cloudy",     "partlyDay",  "partlyNight"],
    3:  ["Overcast",          "cloud",      "cloud"],
    45: ["Fog",               "fog",        "fog"],
    48: ["Rime fog",          "fog",        "fog"],
    51: ["Light drizzle",     "drizzle",    "drizzle"],
    53: ["Drizzle",           "drizzle",    "drizzle"],
    55: ["Heavy drizzle",     "drizzle",    "drizzle"],
    56: ["Freezing drizzle",  "sleet",      "sleet"],        // ≈
    57: ["Freezing drizzle",  "sleet",      "sleet"],        // ≈
    61: ["Light rain",        "rain",       "rain"],
    63: ["Rain",              "rain",       "rain"],
    65: ["Heavy rain",        "rain",       "rain"],
    66: ["Freezing rain",     "sleet",      "sleet"],        // ≈
    67: ["Freezing rain",     "sleet",      "sleet"],        // ≈
    71: ["Light snow",        "snow",       "snow"],
    73: ["Snow",              "snow",       "snow"],
    75: ["Heavy snow",        "snow",       "snow"],
    77: ["Snow grains",       "snow",       "snow"],         // ≈
    80: ["Showers",           "rain",       "rain"],         // ≈ no sun-behind-rain icon yet
    81: ["Showers",           "rain",       "rain"],         // ≈
    82: ["Heavy showers",     "rain",       "rain"],         // ≈
    85: ["Snow showers",      "snow",       "snow"],         // ≈
    86: ["Snow showers",      "snow",       "snow"],         // ≈
    95: ["Thunderstorm",      "thunder",    "thunder"],
    96: ["Storm with hail",   "thunder",    "thunder"],      // ≈
    97: ["Heavy storm",       "thunder",    "thunder"],
    99: ["Storm with hail",   "thunder",    "thunder"]       // ≈
};

function text(code) {
    const entry = CODES[code];
    return entry ? entry[0] : "";
}

function icon(code, isDay) {
    const entry = CODES[code];
    return entry ? entry[isDay ? 1 : 2] : "cloud";
}

// ---------------------------------------------------------------------------
// Icon paths on the UI sketch's 48-unit grid (stroke 3.5). Three layers, drawn
// in this order:
//   behind  - a small sun or moon that the cloud partly covers
//   cloud   - stroked and filled with the background, so it hides `behind`
//   detail  - rain, snow, lightning, or the whole icon when there's no cloud
//
// Placeholders: the real icon set is decided behind the film
// (designs/icons/README.md, "To decide").
// ---------------------------------------------------------------------------
const CLOUD = "M14 36h21a7 7 0 0 0 .6-14A11 11 0 0 0 14.4 21a7.5 7.5 0 0 0-.4 15z";
// The same cloud 6 units higher, to make room for precipitation.
const CLOUD_HIGH = "M14 30h21a7 7 0 0 0 .6-14A11 11 0 0 0 14.4 15a7.5 7.5 0 0 0-.4 15z";
// The cloud scaled by 0.82 and moved to the lower right, in front of a small
// sun or moon (the sketch's `translate(9 11) scale(0.82)`, applied by hand).
const CLOUD_FRONT = "M20.48 38.88h17.22a5.74 5.74 0 0 0 .492-11.48"
                  + "A9.02 9.02 0 0 0 20.808 26.58a6.15 6.15 0 0 0-.328 12.3z";

const SUN = "M32 24a8 8 0 1 1-16 0a8 8 0 1 1 16 0z"
          + "M24 6v5M24 37v5M6 24h5M37 24h5"
          + "M11.3 11.3l3.5 3.5M33.2 33.2l3.5 3.5M36.7 11.3l-3.5 3.5M14.8 33.2l-3.5 3.5";
const SUN_SMALL = "M23 17a6 6 0 1 1-12 0a6 6 0 1 1 12 0z"
                + "M17 5v3M5 17h3M8.5 8.5l2.1 2.1M25.5 8.5l-2.1 2.1M8.5 25.5l2.1-2.1";
const MOON = "M30 7a17 17 0 1 0 11 27A14 14 0 0 1 30 7z";
// MOON scaled by 0.55 and moved to (2, 2).
const MOON_SMALL = "M18.5 5.85a9.35 9.35 0 1 0 6.05 14.85A7.7 7.7 0 0 1 18.5 5.85z";

const ICONS = {
    sun:         { behind: "",         cloud: "",          detail: SUN },
    moon:        { behind: "",         cloud: "",          detail: MOON },
    partlyDay:   { behind: SUN_SMALL,  cloud: CLOUD_FRONT, detail: "" },
    partlyNight: { behind: MOON_SMALL, cloud: CLOUD_FRONT, detail: "" },
    cloud:       { behind: "",         cloud: CLOUD,       detail: "" },
    fog:         { behind: "",         cloud: CLOUD_HIGH,  detail: "M12 37h24M16 43h16" },
    drizzle:     { behind: "",         cloud: CLOUD_HIGH,  detail: "M18 37l-1 3M26 37l-1 3M34 37l-1 3" },
    rain:        { behind: "",         cloud: CLOUD_HIGH,  detail: "M18 36l-2 6M26 36l-2 6M34 36l-2 6" },
    // two drops around a flake
    sleet:       { behind: "",         cloud: CLOUD_HIGH,
                   detail: "M17 36l-2 6M35 36l-2 6M25 35.5v7M22 37.25l6 3.5M22 40.75l6-3.5" },
    snow:        { behind: "",         cloud: CLOUD_HIGH,
                   detail: "M18 35.5v7M15 37.25l6 3.5M15 40.75l6-3.5"
                         + "M32 35.5v7M29 37.25l6 3.5M29 40.75l6-3.5" },
    thunder:     { behind: "",         cloud: CLOUD_HIGH,  detail: "M26 32l-5 7h7l-5 7" },
    wind:        { behind: "",         cloud: "",
                   detail: "M6 18h22a5 5 0 1 0-5-5M6 26h30a5 5 0 1 1-5 5M6 34h15" }
};

function iconPaths(name) {
    return ICONS[name] || ICONS.cloud;
}
