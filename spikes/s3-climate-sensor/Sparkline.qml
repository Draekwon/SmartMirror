import QtQuick
import SpikeClimate

// ---------------------------------------------------------------------------
// One series over a sliding time window: newest point at the right edge,
// older points scroll left as `nowMs` advances. No grid lines (hairlines);
// the range is printed as text next to the chart instead.
// ---------------------------------------------------------------------------
Canvas {
    id: chart

    property var points: []                 // [{ t: msSinceEpoch, v: number }], oldest first
    property double nowMs: Date.now()
    property double windowMs: 10 * 60 * 1000
    // Smallest vertical range drawn, so sensor noise of a few hundredths
    // doesn't get stretched into a dramatic zig-zag.
    property real minSpan: 1
    property color lineColor: Theme.text

    readonly property var shown: points.filter(p => p.t >= nowMs - windowMs)
    readonly property real lo: shown.length ? Math.min(...shown.map(p => p.v)) : NaN
    readonly property real hi: shown.length ? Math.max(...shown.map(p => p.v)) : NaN

    antialiasing: true

    onShownChanged: requestPaint()
    onLineColorChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        const pts = chart.shown;
        if (pts.length < 2)
            return;

        const pad = 12;                         // room for the line width and the end dot
        const mid = (chart.lo + chart.hi) / 2;
        const span = Math.max(chart.hi - chart.lo, chart.minSpan);
        const yLo = mid - span / 2;
        const t0 = chart.nowMs - chart.windowMs;
        const x = p => pad + (p.t - t0) / chart.windowMs * (width - 2 * pad);
        const y = p => height - pad - (p.v - yLo) / span * (height - 2 * pad);

        ctx.lineWidth = 6;
        ctx.lineJoin = "round";
        ctx.lineCap = "round";
        ctx.strokeStyle = chart.lineColor;
        ctx.beginPath();
        ctx.moveTo(x(pts[0]), y(pts[0]));
        for (let i = 1; i < pts.length; ++i)
            ctx.lineTo(x(pts[i]), y(pts[i]));
        ctx.stroke();

        const last = pts[pts.length - 1];
        ctx.fillStyle = chart.lineColor;
        ctx.beginPath();
        ctx.arc(x(last), y(last), 11, 0, 2 * Math.PI);
        ctx.fill();
    }
}
