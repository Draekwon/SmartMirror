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
// Per cell:
//   no data, no error  -> nothing at all, not even the caption
//   data               -> values; amber when stale or failing (last-good)
//   data + error       -> values, and the error in red after the caption
//   error, no data     -> the error in red where the values would be
// Missing numbers are NaN, a missing condition is weatherCode -1.
// ---------------------------------------------------------------------------
Item {
    id: strip

    property real insideTemperature: NaN
    property real insideHumidity: NaN
    property int insideState: 0
    property string insideError

    property real outsideTemperature: NaN
    property real outsideHumidity: NaN
    property int weatherCode: -1
    property bool isDay: true
    // Strong gusts override the WMO condition; wind has no WMO code.
    property bool windy: false
    property int outsideState: 0
    property string outsideError

    property bool animate: true

    readonly property real cellWidth: (width - 48) / 2

    // Baselines within the strip.
    readonly property real captionBaseline: 23.6
    readonly property real conditionBaseline: 70
    readonly property real temperatureBaseline: 151.6
    readonly property real humidityBaseline: 118
    readonly property real humidityLabelBaseline: 147.6
    readonly property real errorTop: 44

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
        property string error
        // Outside: a condition alone already counts as data.
        property bool hasExtra: false
        default property alias extra: valueColumn.data

        readonly property bool hasTemperature: !isNaN(temperature)
        readonly property bool hasHumidity: !isNaN(humidity)
        readonly property bool hasData: hasTemperature || hasHumidity || hasExtra
        readonly property bool hasError: error !== ""
        readonly property color valueColor: freshness >= 1 ? Theme.warn : Theme.text

        width: strip.cellWidth
        height: strip.height
        visible: hasData || hasError

        Caption {
            id: captionText
            text: cell.caption
        }

        // Last-good data and a failure: the error goes after the caption.
        MirrorText {
            x: captionText.implicitWidth + 16
            y: strip.captionBaseline - baselineOffset
            width: cell.width - x
            visible: cell.hasData && cell.hasError
            elide: Text.ElideRight
            text: cell.error
            color: Theme.critical
            font.pixelSize: 24
        }

        // No data: the error takes the place of the values.
        MirrorText {
            y: strip.errorTop
            width: cell.width
            visible: !cell.hasData && cell.hasError
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            text: cell.error
            color: Theme.critical
            font.pixelSize: 30
        }

        RollingText {
            id: temperatureText
            y: strip.temperatureBaseline - baselineOffset
            visible: cell.hasTemperature
            text: Format.temperature(cell.temperature, cell.decimals)
            color: cell.valueColor
            pixelSize: 124
            letterSpacing: -2
            travel: 0
            animate: strip.animate
        }

        Item {
            id: valueColumn
            x: cell.hasTemperature ? temperatureText.implicitWidth + 22 : 0
            width: cell.width - x
            height: cell.height
            visible: cell.hasData

            RollingText {
                y: strip.humidityBaseline - baselineOffset
                visible: cell.hasHumidity
                text: Format.percent(cell.humidity)
                color: cell.valueColor
                pixelSize: 40
                travel: 0
                animate: strip.animate
            }
            MirrorText {
                y: strip.humidityLabelBaseline - baselineOffset
                visible: cell.hasHumidity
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
        error: strip.insideError
    }

    Cell {
        id: outside

        readonly property bool hasCondition: strip.windy || strip.weatherCode >= 0

        x: strip.cellWidth + 48
        caption: "OUTSIDE"
        temperature: strip.outsideTemperature
        humidity: strip.outsideHumidity
        freshness: strip.outsideState
        error: strip.outsideError
        hasExtra: hasCondition

        // The condition line above humidity: icon and a word.
        WeatherIcon {
            id: conditionIcon
            y: 38
            visible: outside.hasCondition
            size: 40
            kind: strip.windy ? "wind" : WeatherCodes.icon(strip.weatherCode, strip.isDay)
            color: outside.valueColor
        }
        MirrorText {
            x: conditionIcon.width + 10
            y: strip.conditionBaseline - baselineOffset
            width: parent.width - x
            visible: outside.hasCondition
            elide: Text.ElideRight
            text: strip.windy ? "Windy" : WeatherCodes.text(strip.weatherCode)
            color: outside.valueColor
            font.pixelSize: 30
        }
    }
}
