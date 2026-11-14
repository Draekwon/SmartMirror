.pragma library

// ---------------------------------------------------------------------------
// Text formatting shared by the zones. English labels as in the UI sketch,
// hard-coded so the result doesn't depend on the device's locale.
// ---------------------------------------------------------------------------

const MINUS = "−";      // a real minus sign; Barlow has one, "-" is a hyphen
const DAYS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun",
                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

function pad2(n) {
    return (n < 10 ? "0" : "") + n;
}

// "07:42", in the device's time zone (Europe/Berlin on the Pi).
function clock(date) {
    return pad2(date.getHours()) + ":" + pad2(date.getMinutes());
}

// "Mon 19 Oct"
function day(date) {
    return DAYS[date.getDay()] + " " + date.getDate() + " " + MONTHS[date.getMonth()];
}

// Rounded number with a proper minus and no "-0". NaN means "no value".
function number(value, decimals) {
    if (value === undefined || value === null || isNaN(value)) {
        return "–";
    }
    let text = Number(value).toFixed(decimals);
    if (Number(text) === 0) {
        text = Number(0).toFixed(decimals);
    }
    return text.replace("-", MINUS);
}

// "21.4°", "−3°"
function temperature(value, decimals) {
    return number(value, decimals || 0) + "°";
}

// "47 %", with the space the sketch uses.
function percent(value) {
    return number(value, 0) + " %";
}

// "12 s", "6 min", "2 h"
function age(seconds) {
    if (seconds < 60) {
        return Math.max(0, Math.floor(seconds)) + " s";
    }
    if (seconds < 3600) {
        return Math.floor(seconds / 60) + " min";
    }
    return Math.floor(seconds / 3600) + " h";
}
