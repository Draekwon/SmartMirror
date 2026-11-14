pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format
import "WeatherCodes.js" as WeatherCodes

// ---------------------------------------------------------------------------
// Forecast strip, 210 px: "Max 12° / Min 6° · Sunset 18:12", then seven
// columns of hour, icon, temperature and precipitation probability.
//
// Model roles: hour (int, 0-23), weatherCode (int), isDay (bool),
// temperature (real, °C), precipitation (int, %).
// ---------------------------------------------------------------------------
Item {
    id: strip

    property real todayMax: NaN
    property real todayMin: NaN
    // The next sunrise and the next sunset; the header names whichever comes
    // first, so it says "Sunset" in the afternoon and "Sunrise" at night.
    property date sunrise
    property date sunset
    property var forecast
    property int freshness: 0

    readonly property bool sunsetNext: sunset.getTime() < sunrise.getTime()
    readonly property date nextSunEvent: sunsetNext ? sunset : sunrise

    MirrorText {
        y: 29.8 - baselineOffset
        text: "Max " + Format.temperature(strip.todayMax) + " / Min " + Format.temperature(strip.todayMin)
              + " · " + (strip.sunsetNext ? "Sunset " : "Sunrise ") + Format.clock(strip.nextSunEvent)
        color: Theme.stateColor(strip.freshness, Theme.text)
        font.pixelSize: 32
    }

    Row {
        y: 46
        width: strip.width

        Repeater {
            model: strip.forecast

            delegate: Item {
                id: column

                required property int hour
                required property int weatherCode
                required property bool isDay
                required property real temperature
                required property int precipitation

                width: strip.width / 7
                height: 158

                MirrorText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 26.2 - baselineOffset
                    text: Format.pad2(column.hour)
                    color: Theme.textSecondary
                    font.pixelSize: 28
                }
                WeatherIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 34
                    size: 52
                    kind: WeatherCodes.icon(column.weatherCode, column.isDay)
                }
                MirrorText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 126 - baselineOffset
                    text: Format.temperature(column.temperature)
                    font.pixelSize: 40
                }
                MirrorText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 153.6 - baselineOffset
                    text: Format.percent(column.precipitation)
                    color: Theme.textSecondary
                    font.pixelSize: 24
                }
            }
        }
    }
}
