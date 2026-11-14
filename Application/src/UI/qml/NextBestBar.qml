import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// Next Best bar, 80 px: the answer, in the one accent colour on screen.
// "U7 → Rudow   leave in 4 min". When transit data is stale, an amber
// "6 MIN OLD" badge says how far to trust it.
// ---------------------------------------------------------------------------
Rectangle {
    id: bar

    property bool valid: false
    property string line
    property string product
    property string direction
    property int leaveMinutes: 0
    property bool stale: false
    property string staleText
    property bool animate: true

    // Inside the 3 px border and 24 px padding of the sketch.
    readonly property int inset: Theme.borderWidth + 24
    readonly property real leaveBaseline: 60

    color: "transparent"
    radius: 16
    border.width: Theme.borderWidth
    border.color: Theme.accent

    LineBadge {
        id: badge
        x: bar.inset
        anchors.verticalCenter: parent.verticalCenter
        visible: bar.valid
        line: bar.line
        product: bar.product
    }

    LineIcon {
        id: arrow
        anchors.left: badge.right
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        visible: bar.valid
        size: 40
        strokeWidth: 2.6
        color: Theme.accent
        path: "M4 12h15M13 6l6 6-6 6"
    }

    MirrorText {
        anchors.left: bar.valid ? arrow.right : parent.left
        anchors.leftMargin: bar.valid ? 16 : bar.inset
        anchors.right: staleBadge.visible ? staleBadge.left : leave.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        elide: Text.ElideRight
        text: bar.valid ? bar.direction : "Nothing to catch right now"
        color: Theme.accent
        font.pixelSize: 44
    }

    StaleBadge {
        id: staleBadge
        anchors.right: leave.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        visible: bar.stale
        text: bar.staleText
    }

    Item {
        id: leave
        anchors.right: parent.right
        anchors.rightMargin: bar.inset
        width: leaveLabel.implicitWidth + 10 + leaveValue.implicitWidth
        height: parent.height
        visible: bar.valid

        MirrorText {
            id: leaveLabel
            y: bar.leaveBaseline - baselineOffset
            text: "leave in"
            color: Theme.accent
            font.pixelSize: 32
        }
        RollingText {
            id: leaveValue
            x: leaveLabel.implicitWidth + 10
            y: bar.leaveBaseline - baselineOffset
            text: bar.leaveMinutes + " min"
            color: Theme.accent
            pixelSize: 52
            weight: Font.DemiBold
            animate: bar.animate
        }
    }
}
