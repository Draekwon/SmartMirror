pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format

// ---------------------------------------------------------------------------
// Status bar, 40 px: health dots per domain, the transit update age and the
// SoC temperature. Diagnostics, so it's small and right-aligned, and only
// draws attention by changing colour (PLAN.md §2).
//
// States everywhere: 0 ok, 1 stale, 2 failing.
// ---------------------------------------------------------------------------
Item {
    id: bar

    // [{ label: "Transit", state: 0 }, ...]
    property var health: []
    property int transitAgeSeconds: 0
    property int transitState: 0
    property real socTemperature: NaN
    property real socMaxToday: NaN
    property int socState: 0

    // The sketch's line box is 26 px, centred in the 40 px bar.
    readonly property real textBaseline: 28.8

    Row {
        anchors.right: parent.right
        height: parent.height
        spacing: 28

        Row {
            height: parent.height
            spacing: 18

            Repeater {
                model: bar.health

                delegate: Item {
                    id: entry
                    required property var modelData

                    width: dot.width + 7 + label.implicitWidth
                    height: bar.height

                    Rectangle {
                        id: dot
                        anchors.verticalCenter: parent.verticalCenter
                        width: 12
                        height: 12
                        radius: 6
                        color: Theme.stateColor(entry.modelData.state, Theme.text)
                    }
                    MirrorText {
                        id: label
                        x: dot.width + 7
                        y: bar.textBaseline - baselineOffset
                        text: entry.modelData.label
                        color: Theme.textSecondary
                        font.pixelSize: 22
                    }
                }
            }
        }

        MirrorText {
            y: bar.textBaseline - baselineOffset
            text: bar.transitState === 0
                  ? "updated " + Format.age(bar.transitAgeSeconds) + " ago"
                  : "transit " + Format.age(bar.transitAgeSeconds) + " old"
            color: Theme.stateColor(bar.transitState, Theme.textSecondary)
            font.pixelSize: 22
        }

        MirrorText {
            y: bar.textBaseline - baselineOffset
            // "SoC 48° (max 61° today)": the maximum is the number that says
            // whether the enclosure works.
            text: "SoC " + Format.temperature(bar.socTemperature)
                  + " (max " + Format.temperature(bar.socMaxToday) + " today)"
            color: Theme.stateColor(bar.socState, Theme.textSecondary)
            font.pixelSize: 22
        }
    }
}
