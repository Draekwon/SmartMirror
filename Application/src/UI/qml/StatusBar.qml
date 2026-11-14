pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format

// ---------------------------------------------------------------------------
// Status bar, 40 px: a health dot per domain that has reported, the transit
// update age, and the SoC temperature. Diagnostics, so it's small and
// right-aligned, and only draws attention by changing colour (PLAN.md §2).
// Anything without data is left out, so the row shrinks to what is known.
//
// States everywhere: 0 ok, 1 stale, 2 failing.
// ---------------------------------------------------------------------------
Item {
    id: bar

    // [{ label: "Transit", state: 0 }, ...]: only domains that reported.
    property var health: []
    property int transitAgeSeconds: -1          // -1: no transit data yet
    property bool transitStale: false           // the age is past the stale threshold
    property int transitState: 0
    property real socTemperature: NaN
    property real socMaxToday: NaN
    property int socLevel: 0                    // 0 normal, 1 warn, 2 critical
    property int piHealthState: 0
    property string piHealthError

    // The sketch's line box is 26 px, centred in the 40 px bar.
    readonly property real textBaseline: 28.8

    Row {
        anchors.right: parent.right
        height: parent.height
        spacing: 28

        Row {
            height: parent.height
            spacing: 18
            visible: healthRepeater.count > 0

            Repeater {
                id: healthRepeater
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
            visible: bar.transitAgeSeconds >= 0
            // The wording follows the age; the colour follows the state, so a
            // fetch that just failed reads "updated 12 s ago" in red.
            text: bar.transitStale
                  ? "transit " + Format.age(bar.transitAgeSeconds) + " old"
                  : "updated " + Format.age(bar.transitAgeSeconds) + " ago"
            color: Theme.stateColor(bar.transitState, Theme.textSecondary)
            font.pixelSize: 22
        }

        MirrorText {
            y: bar.textBaseline - baselineOffset
            visible: !isNaN(bar.socTemperature)
            // "SoC 48° (max 61° today)": the maximum is the number that says
            // whether the enclosure works. Amber also when the reading is old.
            text: "SoC " + Format.temperature(bar.socTemperature)
                  + (isNaN(bar.socMaxToday) ? "" : " (max " + Format.temperature(bar.socMaxToday) + " today)")
            color: Theme.stateColor(Math.max(bar.socLevel, bar.piHealthState >= 1 ? 1 : 0),
                                    Theme.textSecondary)
            font.pixelSize: 22
        }

        MirrorText {
            y: bar.textBaseline - baselineOffset
            width: Math.min(implicitWidth, 420)
            visible: bar.piHealthError !== ""
            elide: Text.ElideRight
            text: "SoC: " + bar.piHealthError
            color: Theme.critical
            font.pixelSize: 22
        }
    }
}
