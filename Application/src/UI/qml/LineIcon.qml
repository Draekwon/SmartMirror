import QtQuick
import QtQuick.Shapes
import MirrorUi

// ---------------------------------------------------------------------------
// A stroked line icon from SVG path data, drawn on a `grid`-unit square and
// scaled to `size`. The stroke scales with it, so `strokeWidth` is in grid
// units: 2.4 of 24 is 2.6 px at the sketch's 26 px walk icon, clear of
// "hairline".
//
// Shapes rather than SVG files so the colour can be bound (amber warnings),
// and the curve renderer antialiases without multisampling. The Pi has
// qml6-module-qtquick-shapes installed.
// ---------------------------------------------------------------------------
Item {
    id: icon

    property string path
    property real grid: 24
    property real strokeWidth: 2.4
    property color color: Theme.text
    property int size: 26

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: icon.grid
        height: icon.grid
        scale: icon.size / icon.grid
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: icon.color
            strokeWidth: icon.strokeWidth
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.path }
        }
    }
}
