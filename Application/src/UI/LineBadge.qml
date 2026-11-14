import QtQuick
import MirrorUi

// Line name on its BVG colour: "U7", "S46", "M29".
Rectangle {
    id: badge

    property string line
    property string product

    implicitWidth: 96
    implicitHeight: 50
    radius: 10
    color: Theme.lineColor(product)

    MirrorText {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        // Long names ("RE1", "X11") shrink rather than overflow the badge.
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 22
        text: badge.line
        color: "#ffffff"
        font.pixelSize: 32
        font.weight: Font.Bold
    }
}
