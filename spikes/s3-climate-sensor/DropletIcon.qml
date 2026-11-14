import QtQuick
import SpikeClimate

// ---------------------------------------------------------------------------
// A droplet filled from the bottom up to `level` (0..1). Canvas for the same
// reason as ThermometerIcon; the fill is clipped to the droplet's own path.
// ---------------------------------------------------------------------------
Canvas {
    id: icon

    property real level: 0
    property color outline: Theme.text
    property color fluid: Theme.humidity

    implicitWidth: 170
    implicitHeight: 240
    antialiasing: true

    Behavior on level { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }

    onLevelChanged: requestPaint()
    onOutlineChanged: requestPaint()
    onFluidChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();

        const s = Theme.stroke;
        const r = (width - s) / 2 - 2;          // the round bottom
        const cx = width / 2;
        const cy = height - s / 2 - r;
        const tipY = s / 2 + 6;
        // The straight sides are tangents from the tip to the circle.
        const b = Math.acos(r / (cy - tipY));
        const tracePath = () => {
            ctx.beginPath();
            ctx.moveTo(cx, tipY);
            ctx.arc(cx, cy, r, -Math.PI / 2 + b, 3 * Math.PI / 2 - b, false);
            ctx.closePath();
        };

        const level = Math.max(0, Math.min(1, icon.level));
        const bottom = cy + r;
        ctx.save();
        tracePath();
        ctx.clip();
        ctx.fillStyle = icon.fluid;
        ctx.fillRect(0, bottom - (bottom - tipY) * level, width, height);
        ctx.restore();

        ctx.lineWidth = s;
        ctx.lineJoin = "round";
        ctx.strokeStyle = icon.outline;
        tracePath();
        ctx.stroke();
    }
}
