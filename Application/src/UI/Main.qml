pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi
import "Format.js" as Format

// ---------------------------------------------------------------------------
// Root of the panel UI: the window, the portrait canvas, the awake gate and
// the wake / sleep transitions. The zones only lay out and format what they
// are given; nothing below this file owns a clock or decides when to animate.
// ---------------------------------------------------------------------------
Window {
    id: window

    // Set by CUiController.
    required property int rotationDeg
    property string previewScenario: "work"

    // THE awake gate (PLAN.md §3), written by CUiController::SetAwake(). While
    // it is false no timer runs and nothing animates: the tick stops, the
    // warning pager stops, and value changes swap without animation.
    property bool awake: true

    // True while the zones are shown. It turns false only once the sleep
    // fade has finished, so the zones reset unseen, ready for the next reveal.
    property bool revealed: false

    // The 1 Hz tick. Everything that moves with time reads this.
    property date now: new Date()

    // Half size on a desktop; eglfs always makes the window full screen.
    width: 540
    height: 960
    visible: true
    color: Theme.background
    title: "SmartMirror"

    PreviewData {
        id: preview
        scenario: window.previewScenario
        now: window.now
    }

    // ------------------------------------------------------------------------
    // Tick, sleep, wake
    // ------------------------------------------------------------------------
    Timer {
        id: tick
        repeat: false
        onTriggered: window.tickNow()
    }

    function tickNow() {
        now = new Date();
        if (awake) {
            // Re-armed every time to land just after the next full second, so
            // the clock turns over with the minute rather than up to 1 s late.
            tick.interval = 1000 - now.getMilliseconds() + 20;
            tick.start();
        }
    }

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
        // Refresh at once on wake (PLAN.md §4 data-flow rules).
        tickNow();
    }

    function sleep() {
        tick.stop();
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

    // Desktop preview only, goes away with PreviewData:
    // Space sleeps / wakes, S switches scenario, Q quits.
    Shortcut {
        sequence: "Space"
        onActivated: window.awake = !window.awake
    }
    Shortcut {
        sequence: "S"
        onActivated: window.previewScenario = window.previewScenario === "home" ? "work" : "home"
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
            // the rest top to bottom.

            Zone {
                order: 2
                height: Theme.statusBarHeight
                revealed: window.revealed

                StatusBar {
                    anchors.fill: parent
                    health: preview.health
                    transitAgeSeconds: preview.transitAgeSeconds
                    transitState: preview.transitState
                    socTemperature: preview.socTemperature
                    socMaxToday: preview.socMaxToday
                    socState: preview.socState
                }
            }

            Zone {
                order: 0
                height: Theme.clockHeight
                revealed: window.revealed

                ClockBlock {
                    anchors.fill: parent
                    now: window.now
                    modeLabel: preview.modeLabel
                    animate: window.awake
                }
            }

            Zone {
                order: 3
                height: Theme.climateHeight
                revealed: window.revealed

                ClimateStrip {
                    anchors.fill: parent
                    insideTemperature: preview.insideTemperature
                    insideHumidity: preview.insideHumidity
                    insideState: preview.insideState
                    outsideTemperature: preview.outsideTemperature
                    outsideHumidity: preview.outsideHumidity
                    weatherCode: preview.weatherCode
                    isDay: preview.isDay
                    windy: preview.windy
                    outsideState: preview.weatherState
                    animate: window.awake
                }
            }

            Zone {
                order: 4
                height: Theme.forecastHeight
                revealed: window.revealed

                ForecastStrip {
                    anchors.fill: parent
                    todayMax: preview.todayMax
                    todayMin: preview.todayMin
                    sunrise: preview.sunrise
                    sunset: preview.sunset
                    forecast: preview.forecast
                    freshness: preview.weatherState
                }
            }

            Zone {
                order: 1
                height: Theme.nextBestHeight
                revealed: window.revealed

                NextBestBar {
                    anchors.fill: parent
                    valid: preview.nextBestValid
                    line: preview.nextBestLine
                    product: preview.nextBestProduct
                    direction: preview.nextBestDirection
                    leaveMinutes: preview.nextBestLeaveMinutes
                    stale: preview.transitState !== 0
                    staleText: Format.age(preview.transitAgeSeconds).toUpperCase() + " OLD"
                    animate: window.awake
                }
            }

            Zone {
                order: 5
                height: Theme.boardHeight
                revealed: window.revealed

                DepartureBoard {
                    anchors.fill: parent
                    stops: preview.stops
                    animate: window.awake
                }
            }

            Zone {
                order: 6
                height: Theme.warningsHeight
                revealed: window.revealed

                WarningList {
                    anchors.fill: parent
                    warnings: preview.warnings
                    awake: window.awake
                }
            }
        }
    }
}
