import QtQuick
import SpikeClimate

// ---------------------------------------------------------------------------
// 0–100 % bar with the comfort band filled in and a marker at the current
// value. Plain Rectangles: solid fills and a thick outline, nothing the film
// would smear.
// ---------------------------------------------------------------------------
Item {
    id: gauge

    property real value: 0
    property bool hasValue: false
    property real comfortLow: 40
    property real comfortHigh: 60

    readonly property int markerSize: 60
    readonly property int border: 6

    implicitHeight: markerSize + 16 + dryLabel.implicitHeight

    Rectangle {
        id: track
        width: parent.width
        height: 30
        y: (gauge.markerSize - height) / 2
        radius: height / 2
        color: Theme.background
        border.width: gauge.border
        border.color: Theme.text

        readonly property real innerX: gauge.border
        readonly property real innerWidth: width - 2 * gauge.border

        Rectangle {
            x: track.innerX + track.innerWidth * gauge.comfortLow / 100
            width: track.innerWidth * (gauge.comfortHigh - gauge.comfortLow) / 100
            y: gauge.border
            height: track.height - 2 * gauge.border
            color: Theme.humidity
        }
    }

    // White disc with a black ring, so it reads against both the outline and
    // the band.
    Rectangle {
        visible: gauge.hasValue
        width: gauge.markerSize
        height: gauge.markerSize
        radius: width / 2
        color: Theme.text
        border.width: 10
        border.color: Theme.background
        x: track.innerX + track.innerWidth * Math.max(0, Math.min(100, gauge.value)) / 100 - width / 2

        Behavior on x { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
    }

    MirrorText {
        id: dryLabel
        anchors.left: parent.left
        y: gauge.markerSize + 16
        text: "DRY"
        strong: true
        font.pixelSize: 30
        font.letterSpacing: 3
    }
    MirrorText {
        x: track.innerX + track.innerWidth * (gauge.comfortLow + gauge.comfortHigh) / 200 - width / 2
        y: dryLabel.y
        text: "COMFORT " + gauge.comfortLow + "–" + gauge.comfortHigh + " %"
        strong: true
        font.pixelSize: 30
        font.letterSpacing: 3
    }
    MirrorText {
        anchors.right: parent.right
        y: dryLabel.y
        text: "HUMID"
        strong: true
        font.pixelSize: 30
        font.letterSpacing: 3
    }
}
