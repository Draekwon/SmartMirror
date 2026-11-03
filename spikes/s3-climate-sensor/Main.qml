pragma ComponentBehavior: Bound

import QtQuick
import SpikeClimate

Window {
    id: window

    required property ClimateReadout readout
    required property int rotationDeg
    required property string sensorText

    // Ignored on eglfs, where the first window always fills the screen. On a
    // desktop it gives a half-size portrait window, so 'auto' rotation is 0.
    width: 540
    height: 960
    visible: true
    color: "black"
    title: "SmartMirror S3 — climate sensor"

    // Tokens from designs/ui-sketch. Mirror-film rules: pure black, near-white,
    // nothing thin, no mid-greys. Amber is the one exception and means stale.
    readonly property color textColor: "#f5f5f5"
    readonly property color warnColor: "#ffb020"

    // Ticks once a second so "N s ago" counts up between readings. Without it
    // the age would only change when a reading arrives, i.e. it would always
    // read 0 and prove nothing.
    property double nowMs: Date.now()
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: window.nowMs = Date.now()
    }
    readonly property int ageSeconds: readout.hasReading
        ? Math.max(0, Math.floor((nowMs - readout.lastReadingTime.getTime()) / 1000))
        : 0

    // One labelled value. Inline components can't see the enclosing file's
    // ids, so everything comes in through properties.
    component ReadingBlock: Column {
        id: block

        required property string label
        required property string value
        required property string unit
        required property int valueSize
        required property color labelColor
        required property color valueColor

        spacing: 0

        Text {
            text: block.label
            color: block.labelColor
            font.pixelSize: 52
            font.weight: Font.DemiBold
            font.letterSpacing: 6
        }

        Item {
            width: number.width + unitText.anchors.leftMargin + unitText.width
            height: number.height

            Text {
                id: number
                text: block.value
                color: block.valueColor
                font.pixelSize: block.valueSize
                font.weight: Font.DemiBold
            }
            Text {
                id: unitText
                anchors.left: number.right
                anchors.leftMargin: 20
                anchors.baseline: number.baseline
                text: block.unit
                color: block.valueColor
                font.pixelSize: Math.round(block.valueSize * 0.4)
                font.weight: Font.Medium
            }
        }
    }

    // ======================================================================
    // The S2 rotation wrapper: authored in portrait, rotated as a whole.
    // ======================================================================
    Item {
        id: canvas

        width: 1080
        height: 1920
        anchors.centerIn: parent
        rotation: window.rotationDeg

        // Fit to the window. On the target 1920x1080 panel this comes out at
        // exactly 1.0 -- a quarter-turned 1080x1920 lands 1:1 -- so nothing is
        // scaled there. It only does work on the 4K test monitor (2.0) and the
        // half-size desktop window (0.5).
        readonly property bool quarterTurn: (rotation % 180) !== 0
        scale: Math.min(window.width / (quarterTurn ? height : width),
                        window.height / (quarterTurn ? width : height))

        readonly property int margin: 90
        readonly property string placeholder: "--.-"

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: canvas.margin
            spacing: 12

            Text {
                text: "INDOOR CLIMATE"
                color: window.textColor
                font.pixelSize: 60
                font.weight: Font.DemiBold
                font.letterSpacing: 6
            }
            Text {
                text: window.sensorText
                color: window.textColor
                font.pixelSize: 40
                font.weight: Font.Medium
            }
        }

        Column {
            anchors.left: parent.left
            anchors.leftMargin: canvas.margin
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: -120
            spacing: 90

            ReadingBlock {
                label: "TEMPERATURE"
                value: window.readout.hasReading ? window.readout.temperature.toFixed(1)
                                                 : canvas.placeholder
                unit: "°C"
                valueSize: 280
                labelColor: window.textColor
                valueColor: window.readout.failing ? window.warnColor : window.textColor
            }
            ReadingBlock {
                label: "HUMIDITY"
                value: window.readout.hasReading ? window.readout.humidity.toFixed(1)
                                                 : canvas.placeholder
                unit: "%"
                valueSize: 220
                labelColor: window.textColor
                valueColor: window.readout.failing ? window.warnColor : window.textColor
            }
        }

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: canvas.margin
            spacing: 14

            // Errors sit above the cadence line so the layout below doesn't
            // jump when they appear.
            Text {
                visible: window.readout.errorCount > 0
                width: parent.width
                wrapMode: Text.Wrap
                color: window.warnColor
                font.pixelSize: 42
                font.weight: Font.Medium
                lineHeight: 1.15
                text: {
                    const r = window.readout;
                    const state = !r.failing ? "Recovered."
                                : r.hasReading ? "LAST READING FAILED — values are stale."
                                : "NO READING.";
                    return state + "\n" + r.errorCount + (r.errorCount === 1 ? " error" : " errors")
                           + " since start. Last:\n" + r.lastError;
                }
            }

            Text {
                color: window.textColor
                font.pixelSize: 48
                font.weight: Font.Medium
                text: window.readout.hasReading
                      ? "reading #" + window.readout.readingCount + "  ·  "
                        + window.ageSeconds + " s ago"
                      : "waiting for first reading…"
            }
            Text {
                color: window.textColor
                font.pixelSize: 40
                font.weight: Font.Medium
                text: "measuring every " + window.readout.intervalSeconds + " s"
            }
        }
    }
}
