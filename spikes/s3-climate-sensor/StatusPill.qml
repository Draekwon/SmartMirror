import QtQuick
import SpikeClimate

// Dot + word. pulse() bumps the dot once, so every reading is visible from
// across the room even when the values don't change.
Row {
    id: pill

    property string label
    property color tint: Theme.text

    function pulse() { pulseAnimation.restart() }

    spacing: 18

    Rectangle {
        id: dot
        anchors.verticalCenter: parent.verticalCenter
        width: 28
        height: 28
        radius: width / 2
        color: pill.tint

        SequentialAnimation {
            id: pulseAnimation
            NumberAnimation { target: dot; property: "scale"; to: 1.8; duration: 140; easing.type: Easing.OutQuad }
            NumberAnimation { target: dot; property: "scale"; to: 1.0; duration: 460; easing.type: Easing.InOutQuad }
        }
    }

    MirrorText {
        anchors.verticalCenter: parent.verticalCenter
        text: pill.label
        color: pill.tint
        strong: true
        font.pixelSize: 36
        font.letterSpacing: 4
    }
}
