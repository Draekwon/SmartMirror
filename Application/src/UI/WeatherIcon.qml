pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import MirrorUi
import "WeatherCodes.js" as WeatherCodes

// ---------------------------------------------------------------------------
// Weather pictogram, `kind` from WeatherCodes.icon(). Three layers (see
// WeatherCodes.js) so a cloud can hide the sun behind it: the cloud is filled
// with the background colour, which on a pure black screen is the same as
// "cut out".
// ---------------------------------------------------------------------------
Item {
    id: icon

    property string kind: "cloud"
    property int size: 52
    property color color: Theme.text

    readonly property var paths: WeatherCodes.iconPaths(kind)

    implicitWidth: size
    implicitHeight: size

    component Layer: ShapePath {
        strokeColor: icon.color
        strokeWidth: 3.5
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
    }

    Shape {
        width: 48
        height: 48
        scale: icon.size / 48
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        Layer {
            PathSvg { path: icon.paths.behind }
        }
        Layer {
            fillColor: Theme.background
            PathSvg { path: icon.paths.cloud }
        }
        Layer {
            PathSvg { path: icon.paths.detail }
        }
    }
}
