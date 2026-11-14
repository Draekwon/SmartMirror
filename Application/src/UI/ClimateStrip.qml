pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format
import "WeatherCodes.js" as WeatherCodes

// ---------------------------------------------------------------------------
// Climate strip, 160 px: INSIDE (SHT31) and OUTSIDE (Open-Meteo) side by side,
// temperature big, humidity small. Both cells share their baselines, so the
// two big numbers line up even though only OUTSIDE has a condition line.
//
// A stale or failing domain turns its values amber or red; they stay on
// screen, because last-good beats empty (PLAN.md §4).
// ---------------------------------------------------------------------------
Item {
    id: strip

    property real insideTemperature: NaN
    property real insideHumidity: NaN
    property int insideState: 0

    property real outsideTemperature: NaN
    property real outsideHumidity: NaN
    property int weatherCode: -1
    property bool isDay: true
    // Strong gusts override the WMO condition; wind has no WMO code.
    property bool windy: false
    property int outsideState: 0

    property bool animate: true

    readonly property real cellWidth: (width - 48) / 2

    // Baselines within the strip.
    readonly property real captionBaseline: 23.6
    readonly property real conditionBaseline: 70
    readonly property real temperatureBaseline: 151.6
    readonly property real humidityBaseline: 118
    readonly property real humidityLabelBaseline: 147.6

    component Caption: MirrorText {
        y: strip.captionBaseline - baselineOffset
        color: Theme.textSecondary
        font.pixelSize: 24
        font.weight: Font.DemiBold
        font.letterSpacing: 3
    }

    component Cell: Item {
        id: cell

        property string caption
        property real temperature: NaN
        property int decimals: 0
        property real humidity: NaN
        property int freshness: 0
        default property alias extra: valueColumn.data

        width: strip.cellWidth
        height: strip.height

        readonly property color valueColor: Theme.stateColor(freshness, Theme.text)

        Caption {
            text: cell.caption
        }
        RollingText {
            id: temperatureText
            y: strip.temperatureBaseline - baselineOffset
            text: Format.temperature(cell.temperature, cell.decimals)
            color: cell.valueColor
            pixelSize: 124
            letterSpacing: -2
            travel: 0
            animate: strip.animate
        }
        Item {
            id: valueColumn
            x: temperatureText.implicitWidth + 22
            width: cell.width - x
            height: cell.height

            RollingText {
                y: strip.humidityBaseline - baselineOffset
                text: Format.percent(cell.humidity)
                color: cell.valueColor
                pixelSize: 40
                travel: 0
                animate: strip.animate
            }
            MirrorText {
                y: strip.humidityLabelBaseline - baselineOffset
                text: "humidity"
                color: Theme.textSecondary
                font.pixelSize: 24
            }
        }
    }

    Cell {
        caption: "INSIDE"
        temperature: strip.insideTemperature
        decimals: 1
        humidity: strip.insideHumidity
        freshness: strip.insideState
    }

    Cell {
        id: outside
        x: strip.cellWidth + 48
        caption: "OUTSIDE"
        temperature: strip.outsideTemperature
        humidity: strip.outsideHumidity
        freshness: strip.outsideState

        // The condition line above humidity: icon and a word.
        WeatherIcon {
            id: conditionIcon
            y: 38
            size: 40
            kind: strip.windy ? "wind" : WeatherCodes.icon(strip.weatherCode, strip.isDay)
            color: outside.valueColor
        }
        MirrorText {
            x: conditionIcon.width + 10
            y: strip.conditionBaseline - baselineOffset
            width: parent.width - x
            elide: Text.ElideRight
            text: strip.windy ? "Windy" : WeatherCodes.text(strip.weatherCode)
            color: outside.valueColor
            font.pixelSize: 30
        }
    }
}
