import QtQuick
import MirrorUi

// Amber outlined tag, e.g. "6 MIN OLD": staleness is a first-class state
// (PLAN.md §4, data-flow rules), so it gets a shape, not just a colour.
Rectangle {
    id: badge

    property string text

    implicitWidth: label.implicitWidth + 2 * 12 + 2 * border.width
    implicitHeight: 36
    radius: 10
    color: "transparent"
    border.width: Theme.borderWidth
    border.color: Theme.warn

    MirrorText {
        id: label
        anchors.centerIn: parent
        text: badge.text
        color: Theme.warn
        font.pixelSize: 22
        font.weight: Font.DemiBold
        font.letterSpacing: 1
    }
}
