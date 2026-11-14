pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format
import "WeatherCodes.js" as WeatherCodes

// ---------------------------------------------------------------------------
// Forecast strip, 210 px: "Max 12° / Min 6° · Sunset 18:12", then up to seven
// columns of hour, icon, temperature and precipitation probability.
//
// Only what is known is shown: the header is built from the parts that exist,
// and each column hides what its hour lacks. An error goes at the right of
// the header line when there is data, or in place of everything when there
// is none.
//
// Model roles: hour (int, 0-23), weatherCode (int, -1 none), isDay (bool),
// temperature (real, NaN none), precipitation (int %, -1 none).
// ---------------------------------------------------------------------------
Item {
    id: strip

    property real todayMax: NaN
    property real todayMin: NaN
    // The next sunrise or sunset, whichever comes first. Invalid: unknown.
    property date nextSunEvent
    property bool nextSunEventIsSunset: false
    property var forecast
    property int freshness: 0
    property string error

    readonly property string header: {
        const range = [];
        if (!isNaN(todayMax)) {
            range.push("Max " + Format.temperature(todayMax));
        }
        if (!isNaN(todayMin)) {
            range.push("Min " + Format.temperature(todayMin));
        }
        const parts = [];
        if (range.length > 0) {
            parts.push(range.join(" / "));
        }
        if (!isNaN(nextSunEvent.getTime())) {
            parts.push((nextSunEventIsSunset ? "Sunset " : "Sunrise ") + Format.clock(nextSunEvent));
        }
        return parts.join(" · ");
    }
    readonly property bool hasData: header !== "" || columns.count > 0
    readonly property bool hasError: error !== ""
    readonly property real headerBaseline: 29.8

    MirrorText {
        id: headerText
        y: strip.headerBaseline - baselineOffset
        visible: strip.header !== ""
        text: strip.header
        color: strip.freshness >= 1 ? Theme.warn : Theme.text
        font.pixelSize: 32
    }

    // Data and a failure: the error at the right of the header line.
    MirrorText {
        anchors.right: parent.right
        y: strip.headerBaseline - baselineOffset
        width: Math.min(implicitWidth, strip.width - (headerText.visible ? headerText.implicitWidth + 32 : 0))
        visible: strip.hasData && strip.hasError
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        text: strip.error
        color: Theme.critical
        font.pixelSize: 24
    }

    // No data: the error instead.
    MirrorText {
        width: strip.width
        visible: !strip.hasData && strip.hasError
        wrapMode: Text.Wrap
        maximumLineCount: 3
        elide: Text.ElideRight
        text: strip.error
        color: Theme.critical
        font.pixelSize: 30
    }

    Row {
        y: 46
        width: strip.width

        Repeater {
            id: columns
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
                    visible: column.weatherCode >= 0
                    size: 52
                    kind: WeatherCodes.icon(column.weatherCode, column.isDay)
                    color: strip.freshness >= 1 ? Theme.warn : Theme.text
                }
                MirrorText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 126 - baselineOffset
                    visible: !isNaN(column.temperature)
                    text: Format.temperature(column.temperature)
                    color: strip.freshness >= 1 ? Theme.warn : Theme.text
                    font.pixelSize: 40
                }
                MirrorText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 153.6 - baselineOffset
                    visible: column.precipitation >= 0
                    text: Format.percent(column.precipitation)
                    color: Theme.textSecondary
                    font.pixelSize: 24
                }
            }
        }
    }
}
