pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format

// ---------------------------------------------------------------------------
// Root of the panel UI: the window, the portrait canvas, and the wake / sleep
// transitions. Everything shown comes from `mirror` (CMirrorAdapter, which
// reads MirrorState); the zones only lay out and format it, and show nothing
// where there is no data.
// ---------------------------------------------------------------------------
Window {
    id: window

    // Set by CUiController.
    required property MirrorAdapter mirror
    required property int rotationDeg

    // THE awake gate (PLAN.md §3), from MirrorState. While it is false nothing
    // runs: CUiController stops the 1 Hz tick, the warning pager stops, and
    // value changes swap without animation.
    readonly property bool awake: mirror.awake

    // True while the zones are shown. It turns false only once the sleep
    // fade has finished, so the zones reset unseen, ready for the next reveal.
    property bool revealed: false

    // Half size on a desktop; eglfs always makes the window full screen.
    width: 540
    height: 960
    visible: true
    color: Theme.background
    title: "SmartMirror"

    // ------------------------------------------------------------------------
    // Sleep and wake
    // ------------------------------------------------------------------------
    function wake() {
        sleepFade.stop();
        if (revealed) {
            // Woken during the sleep fade: the zones are still there, just
            // bring the scene back.
            wakeFade.restart();
        } else {
            canvas.opacity = 1;
            revealed = true;
        }
    }

    function sleep() {
        wakeFade.stop();
        sleepFade.restart();
    }

    onAwakeChanged: awake ? wake() : sleep()
    Component.onCompleted: {
        if (awake) {
            wake();
        }
    }

    // Fade to black over ~600 ms before the display goes off, so it never
    // feels like a power cut (PLAN.md §2).
    OpacityAnimator {
        id: sleepFade
        target: canvas
        to: 0
        duration: Theme.durationSleep
        onFinished: window.revealed = false
    }
    OpacityAnimator {
        id: wakeFade
        target: canvas
        to: 1
        duration: Theme.durationMedium
    }

    // Desktop keyboard. Space asks the app to toggle awake -- the UI never
    // writes MirrorState itself. Q quits.
    Shortcut {
        sequence: "Space"
        onActivated: window.mirror.requestAwakeToggle()
    }
    Shortcut {
        sequences: ["Q", StandardKey.Quit]
        onActivated: Qt.quit()
    }

    // ------------------------------------------------------------------------
    // The portrait canvas (spike S2): authored at 1080 x 1920, rotated as a
    // whole to match how the panel is mounted.
    // ------------------------------------------------------------------------
    Item {
        id: canvas

        readonly property bool quarterTurn: window.rotationDeg % 180 !== 0

        width: Theme.canvasWidth
        height: Theme.canvasHeight
        anchors.centerIn: parent
        rotation: window.rotationDeg
        // Shrink to fit, never enlarge. On the 1920 x 1080 panel a
        // quarter-turned 1080 x 1920 canvas maps 1:1, so this is exactly 1.0
        // there and text stays crisp; it only does work in a desktop window.
        scale: Math.min(1,
                        window.width / (quarterTurn ? height : width),
                        window.height / (quarterTurn ? width : height))

        Column {
            x: Theme.pageHorizontal
            y: Theme.pageVertical
            width: canvas.width - 2 * Theme.pageHorizontal
            spacing: Theme.zoneGap

            // `order` is the zone's place in the wake reveal: the clock and the
            // Next Best bar first -- the answer lands before the detail -- then
            // the rest top to bottom. Every zone keeps its height when empty,
            // so nothing below it ever moves.

            Zone {
                order: 2
                height: Theme.statusBarHeight
                revealed: window.revealed

                StatusBar {
                    anchors.fill: parent
                    health: window.mirror.health
                    transitAgeSeconds: window.mirror.transitAgeSeconds
                    transitStale: window.mirror.transitStale
                    transitState: window.mirror.transitState
                    socTemperature: window.mirror.socTemperature
                    socMaxToday: window.mirror.socMaxToday
                    socLevel: window.mirror.socLevel
                    piHealthState: window.mirror.piHealthState
                    piHealthError: window.mirror.piHealthError
                }
            }

            Zone {
                order: 0
                height: Theme.clockHeight
                revealed: window.revealed

                ClockBlock {
                    anchors.fill: parent
                    now: window.mirror.now
                    modeLabel: window.mirror.modeLabel
                    animate: window.awake
                }
            }

            Zone {
                order: 3
                height: Theme.climateHeight
                revealed: window.revealed

                ClimateStrip {
                    anchors.fill: parent
                    insideTemperature: window.mirror.insideTemperature
                    insideHumidity: window.mirror.insideHumidity
                    insideState: window.mirror.insideState
                    insideError: window.mirror.insideError
                    outsideTemperature: window.mirror.outsideTemperature
                    outsideHumidity: window.mirror.outsideHumidity
                    weatherCode: window.mirror.weatherCode
                    isDay: window.mirror.isDay
                    windy: window.mirror.windy
                    outsideState: window.mirror.weatherState
                    outsideError: window.mirror.weatherError
                    animate: window.awake
                }
            }

            Zone {
                order: 4
                height: Theme.forecastHeight
                revealed: window.revealed

                ForecastStrip {
                    anchors.fill: parent
                    todayMax: window.mirror.todayMax
                    todayMin: window.mirror.todayMin
                    nextSunEvent: window.mirror.nextSunEvent
                    nextSunEventIsSunset: window.mirror.nextSunEventIsSunset
                    forecast: window.mirror.forecast
                    freshness: window.mirror.weatherState
                    error: window.mirror.weatherError
                }
            }

            Zone {
                order: 1
                height: Theme.nextBestHeight
                revealed: window.revealed

                NextBestBar {
                    anchors.fill: parent
                    // No departures ever: no bar. The stop cards carry the
                    // errors.
                    visible: window.mirror.hasTransit
                    valid: window.mirror.nextBestValid
                    line: window.mirror.nextBestLine
                    product: window.mirror.nextBestProduct
                    direction: window.mirror.nextBestDirection
                    leaveMinutes: window.mirror.nextBestLeaveMinutes
                    stale: window.mirror.transitStale
                    staleText: Format.age(window.mirror.transitAgeSeconds).toUpperCase() + " OLD"
                    animate: window.awake
                }
            }

            Zone {
                order: 5
                height: Theme.boardHeight
                revealed: window.revealed

                DepartureBoard {
                    anchors.fill: parent
                    stops: window.mirror.stops
                    animate: window.awake
                }
            }

            Zone {
                order: 6
                height: Theme.warningsHeight
                revealed: window.revealed

                WarningList {
                    anchors.fill: parent
                    warnings: window.mirror.warnings
                    awake: window.awake
                }
            }
        }
    }
}
