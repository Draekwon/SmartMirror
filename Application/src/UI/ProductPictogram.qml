import QtQuick
import MirrorUi

// The stop card's mode pictogram: U in a blue square, S in a green circle,
// a bus on purple, T for tram. Shapes follow the BVG signs loosely.
Rectangle {
    id: pictogram

    property string product
    property int size: 38

    readonly property bool isBus: product !== "subway" && product !== "suburban"
                                  && product !== "tram" && product !== "regional"

    implicitWidth: size
    implicitHeight: size
    radius: product === "suburban" ? size / 2 : isBus ? 8 : 6
    color: Theme.lineColor(product)

    MirrorText {
        anchors.centerIn: parent
        visible: !pictogram.isBus
        text: pictogram.product === "subway" ? "U"
            : pictogram.product === "suburban" ? "S"
            : pictogram.product === "tram" ? "T"
            : "R"
        color: "#ffffff"
        font.pixelSize: Math.round(pictogram.size * 0.79)
        font.weight: Font.Bold
    }

    LineIcon {
        anchors.centerIn: parent
        visible: pictogram.isBus
        size: Math.round(pictogram.size * 0.68)
        color: "#ffffff"
        path: "M8 3h8a3 3 0 0 1 3 3v9a3 3 0 0 1-3 3H8a3 3 0 0 1-3-3V6a3 3 0 0 1 3-3z"
            + "M5 11h14M8.5 21v-3M15.5 21v-3"
    }
}
