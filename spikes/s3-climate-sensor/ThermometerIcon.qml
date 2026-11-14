import QtQuick
import SpikeClimate

// ---------------------------------------------------------------------------
// A thermometer whose column rises with `level` (0..1).
//
// Drawn with Canvas rather than loaded as SVG, because the fill follows the
// live value, which a static SVG can't do. Two-tone like the "line" idea in
// designs/icons: a white outline, colour only on the content.
// ---------------------------------------------------------------------------
Canvas {
    id: icon

    property real level: 0
    property bool filled: true              // false: just the outline, e.g. before the first reading
    property color outline: Theme.text
    property color fluid: Theme.temperature

    implicitWidth: 130
    implicitHeight: 360
    antialiasing: true

    Behavior on level { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }

    onLevelChanged: requestPaint()
    onFilledChanged: requestPaint()
    onOutlineChanged: requestPaint()
    onFluidChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();

        const s = Theme.stroke;
        const cx = 56;                          // tube axis; ticks go on the right
        const tubeR = 26;
        const bulbR = 48;
        const top = s / 2 + tubeR;              // centre of the tube's round top
        const bulbY = height - s / 2 - bulbR;   // centre of the bulb
        // Where the tube walls meet the bulb, as an angle from the bulb centre.
        const joinDy = Math.sqrt(bulbR * bulbR - tubeR * tubeR);
        const a = Math.atan2(joinDy, tubeR);

        // Fluid first, so the outline covers its edge.
        if (icon.filled) {
            const gap = s / 2 + 6;
            const colR = tubeR - gap;
            const level = Math.max(0, Math.min(1, icon.level));
            const colTop = bulbY - (bulbY - top) * level;
            ctx.fillStyle = icon.fluid;
            ctx.beginPath();
            ctx.arc(cx, bulbY, bulbR - gap, 0, 2 * Math.PI);
            ctx.fill();
            ctx.fillRect(cx - colR, colTop, 2 * colR, bulbY - colTop);
            ctx.beginPath();
            ctx.arc(cx, colTop, colR, 0, 2 * Math.PI);
            ctx.fill();
        }

        ctx.lineWidth = s;
        ctx.lineJoin = "round";
        ctx.lineCap = "round";
        ctx.strokeStyle = icon.outline;

        // Outline: right wall down, round the bulb, left wall up, over the top.
        ctx.beginPath();
        ctx.moveTo(cx + tubeR, top);
        ctx.lineTo(cx + tubeR, bulbY - joinDy);
        ctx.arc(cx, bulbY, bulbR, -a, Math.PI + a, false);
        ctx.lineTo(cx - tubeR, top);
        ctx.arc(cx, top, tubeR, Math.PI, 2 * Math.PI, false);
        ctx.closePath();
        ctx.stroke();

        // Three scale ticks to the right of the tube.
        ctx.lineWidth = 8;
        for (let i = 1; i <= 3; ++i) {
            const y = top + (bulbY - joinDy - top) * i / 4;
            ctx.beginPath();
            ctx.moveTo(cx + tubeR + 22, y);
            ctx.lineTo(cx + tubeR + 42, y);
            ctx.stroke();
        }
    }
}
