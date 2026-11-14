pragma ComponentBehavior: Bound

import QtQuick
import SpikeClimate

Window {
    id: window

    required property ClimateReadout readout
    required property int rotationDeg
    required property string sensorText

    // How far back the two charts reach.
    property int historySeconds: 10 * 60

    // Ignored on eglfs, where the first window always fills the screen. On a
    // desktop it gives a half-size portrait window, so 'auto' rotation is 0.
    width: 540
    height: 960
    visible: true
    color: Theme.background
    title: "SmartMirror S3 — climate sensor"

    // Ticks once a second: drives the clock, "N s ago" and the charts'
    // scrolling. Without it the age would only change when a reading arrives,
    // i.e. it would always read 0 and prove nothing.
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

    // The last historySeconds of readings, oldest first. Display-only state,
    // so it lives here rather than in C++. A new array is assigned each time;
    // assigning the same array back wouldn't notify the bindings on it.
    property var history: []

    Connections {
        target: window.readout
        function onReadingChanged() {
            const now = Date.now();
            const keepFrom = now - window.historySeconds * 1000;
            window.history = window.history
                .filter(p => p.t >= keepFrom)
                .concat([{ t: now,
                           temperature: window.readout.temperature,
                           humidity: window.readout.humidity }]);
            statusPill.pulse();
        }
    }

    readonly property bool live: readout.hasReading && !readout.failing
    readonly property color valueColor: readout.failing ? Theme.warn : Theme.text
    readonly property string placeholder: "--.-"

    readonly property string comfortWord: !readout.hasReading ? ""
        : readout.humidity < 40 ? "TOO DRY"
        : readout.humidity > 60 ? "TOO HUMID"
        : "COMFORTABLE"

    // Small caps heading used throughout.
    component Caption: MirrorText {
        strong: true
        font.pixelSize: 40
        font.letterSpacing: 6
    }

    // Big number with a smaller unit hung from its top, like the sketch's "21.4°".
    component BigValue: Item {
        id: big

        required property string value
        required property string unit
        property color tint: Theme.text
        property int size: 270

        implicitWidth: number.implicitWidth + 14 + unitText.implicitWidth
        implicitHeight: number.implicitHeight

        MirrorText {
            id: number
            text: big.value
            color: big.tint
            strong: true
            font.pixelSize: big.size
            font.features: ({ "tnum": 1 })    // tabular digits: no jitter as values change
        }
        MirrorText {
            id: unitText
            x: number.implicitWidth + 14
            y: Math.round(big.size * 0.24)
            text: big.unit
            color: big.tint
            strong: true
            font.pixelSize: Math.round(big.size * 0.36)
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

        readonly property int margin: 72
        readonly property int contentWidth: width - 2 * margin
        // Icons sit in a fixed-width column so both numbers start at the same x.
        readonly property int iconColumn: 180
        readonly property int valueX: iconColumn + 40

        // ------------------------------------------------------------------
        // Header: what this is on the left, clock and status on the right.
        // ------------------------------------------------------------------
        Item {
            id: header
            x: canvas.margin
            y: 64
            width: canvas.contentWidth
            height: 150

            Column {
                anchors.left: parent.left
                anchors.top: parent.top
                spacing: 8

                Caption {
                    text: "INDOOR CLIMATE"
                    font.pixelSize: 48
                }
                MirrorText {
                    text: window.sensorText
                    font.pixelSize: 34
                }
            }

            Column {
                anchors.right: parent.right
                anchors.top: parent.top
                spacing: 10

                MirrorText {
                    anchors.right: parent.right
                    text: Qt.formatTime(new Date(window.nowMs), "HH:mm")
                    strong: true
                    font.pixelSize: 72
                    font.features: ({ "tnum": 1 })
                }
                StatusPill {
                    id: statusPill
                    anchors.right: parent.right
                    label: window.live ? "LIVE"
                         : window.readout.hasReading ? "STALE"
                         : window.readout.errorCount > 0 ? "NO DATA"
                         : "WAITING"
                    tint: window.live || window.readout.errorCount === 0 ? Theme.text : Theme.warn
                }
            }
        }

        // ------------------------------------------------------------------
        // Temperature
        // ------------------------------------------------------------------
        Item {
            id: temperatureSection
            x: canvas.margin
            y: 270
            width: canvas.contentWidth
            height: temperatureValue.y + temperatureValue.height

            ThermometerIcon {
                x: (canvas.iconColumn - width) / 2
                anchors.verticalCenter: temperatureValue.verticalCenter
                // 10 °C empty, 35 °C full: indoor values land in the middle.
                level: window.readout.hasReading ? (window.readout.temperature - 10) / 25 : 0
                filled: window.readout.hasReading
            }
            Caption {
                id: temperatureCaption
                x: canvas.valueX
                text: "TEMPERATURE"
            }
            BigValue {
                id: temperatureValue
                x: canvas.valueX - 8              // optical: the digits' side bearing
                anchors.top: temperatureCaption.bottom
                value: window.readout.hasReading ? window.readout.temperature.toFixed(1)
                                                 : window.placeholder
                unit: "°C"
                tint: window.valueColor
            }
        }

        // ------------------------------------------------------------------
        // Humidity, with the comfort gauge under it
        // ------------------------------------------------------------------
        Item {
            id: humiditySection
            x: canvas.margin
            y: temperatureSection.y + temperatureSection.height + 40
            width: canvas.contentWidth
            height: gauge.y + gauge.height

            DropletIcon {
                x: (canvas.iconColumn - width) / 2
                anchors.verticalCenter: humidityValue.verticalCenter
                level: window.readout.hasReading ? window.readout.humidity / 100 : 0
            }
            Caption {
                id: humidityCaption
                x: canvas.valueX
                text: window.comfortWord === "" ? "HUMIDITY" : "HUMIDITY · " + window.comfortWord
            }
            BigValue {
                id: humidityValue
                x: canvas.valueX - 8
                anchors.top: humidityCaption.bottom
                value: window.readout.hasReading ? window.readout.humidity.toFixed(1)
                                                 : window.placeholder
                unit: "%"
                tint: window.valueColor
            }
            HumidityGauge {
                id: gauge
                anchors.top: humidityValue.bottom
                anchors.topMargin: 20
                width: parent.width
                value: window.readout.humidity
                hasValue: window.readout.hasReading
            }
        }

        // ------------------------------------------------------------------
        // History: last ten minutes of both values
        // ------------------------------------------------------------------
        Column {
            id: historySection
            x: canvas.margin
            y: humiditySection.y + humiditySection.height + 64
            width: canvas.contentWidth
            spacing: 20

            Caption {
                text: "LAST " + Math.round(window.historySeconds / 60) + " MINUTES"
            }

            Row {
                spacing: 60

                Repeater {
                    model: [
                        { key: "temperature", color: Theme.temperature, unit: " °C", minSpan: 1 },
                        { key: "humidity",    color: Theme.humidity,    unit: " %",  minSpan: 5 }
                    ]

                    delegate: Column {
                        id: series
                        required property var modelData
                        spacing: 10
                        width: (canvas.contentWidth - 60) / 2

                        Item {
                            width: parent.width
                            height: 190

                            Sparkline {
                                id: sparkline
                                anchors.fill: parent
                                points: window.history.map(p => ({ t: p.t, v: p[series.modelData.key] }))
                                nowMs: window.nowMs
                                windowMs: window.historySeconds * 1000
                                minSpan: series.modelData.minSpan
                                lineColor: series.modelData.color
                            }
                            MirrorText {
                                anchors.centerIn: parent
                                visible: sparkline.shown.length < 2
                                text: "collecting…"
                                font.pixelSize: 34
                            }
                        }
                        MirrorText {
                            text: sparkline.shown.length === 0 ? " "
                                : sparkline.lo.toFixed(1) + " – " + sparkline.hi.toFixed(1)
                                  + series.modelData.unit
                            color: series.modelData.color
                            strong: true
                            font.pixelSize: 38
                        }
                    }
                }
            }
        }

        // ------------------------------------------------------------------
        // Footer: errors (if any) above the cadence line, so the cadence line
        // never moves.
        // ------------------------------------------------------------------
        Column {
            x: canvas.margin
            width: canvas.contentWidth
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 64
            spacing: 24

            Row {
                visible: window.readout.errorCount > 0
                width: parent.width
                spacing: 28

                WarningIcon {
                    id: warningIcon
                }
                MirrorText {
                    width: parent.width - warningIcon.width - parent.spacing
                    wrapMode: Text.Wrap
                    color: Theme.warn
                    font.pixelSize: 36
                    lineHeight: 1.1
                    text: {
                        const r = window.readout;
                        const state = !r.failing ? "Recovered."
                                    : r.hasReading ? "Last reading failed, values are stale."
                                    : "No reading.";
                        return state + " " + r.errorCount + (r.errorCount === 1 ? " error" : " errors")
                               + " since start. Last: " + r.lastError;
                    }
                }
            }

            MirrorText {
                font.pixelSize: 40
                text: (window.readout.hasReading
                       ? "reading #" + window.readout.readingCount + "  ·  "
                         + window.ageSeconds + " s ago"
                       : "waiting for first reading")
                      + "  ·  every " + window.readout.intervalSeconds + " s"
            }
        }
    }
}
