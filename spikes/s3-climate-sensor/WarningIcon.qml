import QtQuick
import SpikeClimate

// Warning triangle, drawn in the warn colour.
Canvas {
    id: icon

    property color tint: Theme.warn

    implicitWidth: 76
    implicitHeight: 68
    antialiasing: true

    onTintChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();

        const s = 8;
        ctx.lineWidth = s;
        ctx.lineJoin = "round";
        ctx.lineCap = "round";
        ctx.strokeStyle = icon.tint;
        ctx.fillStyle = icon.tint;

        ctx.beginPath();
        ctx.moveTo(width / 2, s / 2 + 2);
        ctx.lineTo(width - s / 2, height - s / 2);
        ctx.lineTo(s / 2, height - s / 2);
        ctx.closePath();
        ctx.stroke();

        ctx.beginPath();
        ctx.moveTo(width / 2, height * 0.38);
        ctx.lineTo(width / 2, height * 0.62);
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(width / 2, height * 0.8, s * 0.65, 0, 2 * Math.PI);
        ctx.fill();
    }
}
