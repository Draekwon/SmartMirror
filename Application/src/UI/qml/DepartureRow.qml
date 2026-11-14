import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// One departure, 66 px: line badge · destination · platform · countdown.
//
// Roles (the delegate's required properties): line, product, direction,
// platform (may be empty), minutes (whole minutes until it leaves),
// delayMinutes (0 when on time or without realtime data), hurry (less than
// the hurry slack left once you've walked), cancelled. CDepartureModel
// computes minutes and hurry on its 1 Hz tick from absolute times; this row
// only shows them.
// ---------------------------------------------------------------------------
Item {
    id: row

    required property string line
    required property string product
    required property string direction
    required property string platform
    required property int minutes
    required property int delayMinutes
    required property bool hurry
    required property bool cancelled

    property bool animate: true

    // Countdown column: 230 px, right-aligned, with a fixed 52 px slot for the
    // delay so the minutes line up whether or not a row is late.
    readonly property int countdownWidth: 230
    readonly property int delaySlot: 52
    readonly property real countdownBaseline: 54.6

    // reachable -> hurry eases into amber rather than snapping, so the change
    // reads as a change and not a redraw.
    readonly property color countdownColor: cancelled ? Theme.critical : hurry ? Theme.warn : Theme.text

    height: Theme.departureRowHeight

    LineBadge {
        id: badge
        anchors.verticalCenter: parent.verticalCenter
        line: row.line
        product: row.product
    }

    MirrorText {
        anchors.left: badge.right
        anchors.leftMargin: 20
        anchors.right: platformText.visible ? platformText.left : countdown.left
        anchors.rightMargin: 20
        y: 49.8 - baselineOffset
        elide: Text.ElideRight
        text: row.direction
        font.family: Theme.condensedFamily
        font.pixelSize: 42
    }

    MirrorText {
        id: platformText
        anchors.right: countdown.left
        anchors.rightMargin: 20
        y: 42.6 - baselineOffset
        visible: text !== ""
        text: row.platform
        color: Theme.textSecondary
        font.pixelSize: 24
    }

    Item {
        id: countdown
        anchors.right: parent.right
        width: row.countdownWidth
        height: parent.height

        MirrorText {
            anchors.right: minutesText.left
            anchors.rightMargin: 8
            anchors.baseline: minutesText.baseline
            visible: !row.cancelled && row.minutes > 0
            text: "in"
            color: minutesText.color
            font.pixelSize: 30
        }

        RollingText {
            id: minutesText
            anchors.right: parent.right
            anchors.rightMargin: row.delaySlot + 8
            y: row.countdownBaseline - baselineOffset
            horizontalAlignment: Text.AlignRight
            text: row.cancelled ? "cancelled" : row.minutes > 0 ? row.minutes + "′" : "now"
            color: row.countdownColor
            // "cancelled" at 54 px wouldn't fit the countdown column.
            pixelSize: row.cancelled ? 32 : 54
            weight: Font.DemiBold
            animate: row.animate

            Behavior on color {
                enabled: row.animate
                ColorAnimation { duration: Theme.durationMedium }
            }
        }

        MirrorText {
            x: parent.width - row.delaySlot
            anchors.baseline: minutesText.baseline
            visible: !row.cancelled && row.delayMinutes > 0
            text: "+" + row.delayMinutes
            color: Theme.warn
            font.pixelSize: 32
            font.weight: Font.DemiBold
        }
    }
}
