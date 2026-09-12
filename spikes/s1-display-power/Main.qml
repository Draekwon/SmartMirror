pragma ComponentBehavior: Bound

import QtQuick
import SpikeDisplayPower

Window {
    id: window

    visible: true
    width: Diag.windowWidth
    height: Diag.windowHeight
    color: "black"
    title: "SmartMirror S1 — display power + rotation"

    // Key handling for a USB keyboard plugged into the Pi. The SSH route goes
    // through KeyboardInput (stdin) in C++ instead; both are wired to the same
    // actions, so either works.
    Item {
        anchors.fill: parent
        focus: true
        Keys.onPressed: (event) => {
            switch (event.key) {
            case Qt.Key_5:
                Diag.requestTogglePower();
                event.accepted = true;
                break;
            case Qt.Key_R:
                Diag.requestRotate();
                event.accepted = true;
                break;
            case Qt.Key_F:
                Diag.requestToggleFit();
                event.accepted = true;
                break;
            case Qt.Key_Q:
                Qt.quit();
                event.accepted = true;
                break;
            }
        }
    }

    // ======================================================================
    // THE ROTATION WRAPPER
    //
    // This is the entire EGLFS portrait story. The canvas below is authored in
    // portrait coordinates (1080x1920) exactly as the real app will be. Under
    // EGLFS the window is landscape 1920x1080, because QT_QPA_EGLFS_ROTATION
    // does not apply to Qt Quick -- so the rotation happens here instead.
    // Under a Wayland compositor the output is already transformed, so
    // rotateDeg is 0 and this Item is a plain passthrough.
    //
    // A 1080x1920 item centred in a 1920x1080 window and rotated 90 degrees
    // lands exactly on the panel. Note that `rotation` does not affect layout:
    // the Item still *lays out* as 1080 wide, it is only painted rotated. That
    // is why anchors.centerIn is the right way to place it.
    // ======================================================================
    Item {
        id: canvas

        width: Diag.canvasWidth
        height: Diag.canvasHeight
        anchors.centerIn: parent
        rotation: Diag.rotateDeg

        // How much space the canvas takes up on screen *after* rotation.
        readonly property bool quarterTurn: (Diag.rotateDeg % 180) !== 0
        readonly property real occupiedWidth:  quarterTurn ? height : width
        readonly property real occupiedHeight: quarterTurn ? width  : height
        readonly property real fitScale: Math.min(window.width / occupiedWidth,
                                                  window.height / occupiedHeight)
        readonly property bool fitsNatively: fitScale >= 0.999

        // Fit scales BOTH ways -- up as well as down. Scaling up matters on a
        // screen larger than the canvas (a 4K test monitor), where a 1080x1920
        // canvas would otherwise sit as a small island in the middle and the
        // rotation would be hard to judge.
        scale: Diag.fitToWindow ? fitScale : 1.0

        // ------------------------------------------------------------------
        // Frame. If you can't see all four red edges, the canvas doesn't fit.
        // ------------------------------------------------------------------
        // Border colour now tracks ORIENTATION, not fit. Fit is useless as a
        // signal on a screen bigger than the canvas, where both orientations
        // fit and nothing ever clips.
        Rectangle {
            anchors.fill: parent
            color: "black"
            border.color: Diag.orientationMatches ? "#33ff88" : "#ff4d4d"
            border.width: 8
        }

        // Corner markers — asymmetric on purpose, so orientation is unambiguous.
        Repeater {
            model: [
                { x: 0,    y: 0,    label: "TL" },
                { x: 1,    y: 0,    label: "TR" },
                { x: 0,    y: 1,    label: "BL" },
                { x: 1,    y: 1,    label: "BR" }
            ]
            delegate: Rectangle {
                id: cornerCell
                required property var modelData
                width: 132; height: 72
                color: cornerCell.modelData.label === "TL" ? "#ff4d4d" : "#2a2a2a"
                x: cornerCell.modelData.x === 0 ? 8 : canvas.width - cornerCell.width - 8
                y: cornerCell.modelData.y === 0 ? 8 : canvas.height - cornerCell.height - 8
                Text {
                    anchors.centerIn: parent
                    text: cornerCell.modelData.label
                    color: "white"
                    font.pixelSize: 34
                    font.weight: Font.DemiBold
                }
            }
        }

        // Edge labels — read these off the physical panel to confirm which way
        // is actually up once the monitor is mounted rotated.
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 96
            text: "▲  T O P   E D G E  ▲"
            color: "#33ff88"
            font.pixelSize: 40
            font.weight: Font.DemiBold
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: canvas.height - height - 96
            text: "▼  B O T T O M   E D G E  ▼"
            color: "#33ff88"
            font.pixelSize: 40
            font.weight: Font.DemiBold
        }
        Text {
            text: "LEFT"
            color: "#8899aa"
            font.pixelSize: 34
            rotation: -90
            transformOrigin: Item.Center
            x: 30 - width / 2 + height / 2
            y: canvas.height / 2 - height / 2
        }
        Text {
            text: "RIGHT"
            color: "#8899aa"
            font.pixelSize: 34
            rotation: 90
            transformOrigin: Item.Center
            x: canvas.width - 30 - width / 2 - height / 2
            y: canvas.height / 2 - height / 2
        }

        // ------------------------------------------------------------------
        // Content
        // ------------------------------------------------------------------
        Column {
            anchors.centerIn: parent
            width: parent.width - 160
            spacing: 44

            // Big live phase readout. Visible from across the room, which is
            // the point: you need to read it while standing at the mirror.
            Column {
                width: parent.width
                spacing: 10

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: Diag.phase
                    color: "white"
                    font.pixelSize: 78
                    font.weight: Font.Bold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    visible: Diag.secondsLeft > 0
                    text: Diag.secondsLeft + " s"
                    color: "#ffb000"
                    font.pixelSize: 120
                    font.weight: Font.Bold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "cycle " + Diag.cycleIndex + " / " + Diag.cycleCount
                    color: "#8899aa"
                    font.pixelSize: 36
                }
            }

            Rectangle { width: parent.width; height: 2; color: "#333333" }

            // The S2 verdict, stated on screen.
            Column {
                width: parent.width
                spacing: 12

                Text {
                    text: "ROTATION"
                    color: "#8899aa"
                    font.pixelSize: 30
                    font.weight: Font.DemiBold
                    font.letterSpacing: 4
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: Diag.orientationMatches
                          ? "✓ Rotation " + Diag.rotateDeg + "° puts the "
                            + (Diag.canvasIsPortrait ? "portrait" : "landscape")
                            + " canvas the same way round as the "
                            + (Diag.screenIsLandscape ? "landscape" : "portrait")
                            + " screen. If you are reading this comfortably, "
                            + "rotation works."
                          : "✗ Rotation " + Diag.rotateDeg + "° leaves a "
                            + (Diag.canvasIsPortrait ? "portrait" : "landscape")
                            + " canvas on a "
                            + (Diag.screenIsLandscape ? "landscape" : "portrait")
                            + " screen. Press r. If this text is upright and the "
                            + "screen is landscape, no rotation was applied."
                    color: Diag.orientationMatches ? "#33ff88" : "#ff4d4d"
                    font.pixelSize: 34
                    font.weight: Font.Medium
                    lineHeight: 1.25
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    visible: canvas.fitScale > 1.05
                    text: "Screen is larger than the canvas (fit ×"
                          + canvas.fitScale.toFixed(2) + "), so the canvas fits in "
                          + "either orientation and clipping proves nothing here. "
                          + "Press f to scale it up and fill the screen."
                    color: "#ffb000"
                    font.pixelSize: 26
                    lineHeight: 1.25
                }
            }

            Rectangle { width: parent.width; height: 2; color: "#333333" }

            // Diagnostics. Same values as the console report, so you can read
            // them off a photo of the screen without the SSH session.
            Grid {
                columns: 2
                columnSpacing: 32
                rowSpacing: 14

                component Key: Text {
                    color: "#778899"
                    font.pixelSize: 28
                }
                component Val: Text {
                    color: "white"
                    font.pixelSize: 28
                    font.weight: Font.Medium
                }

                Key { text: "QPA platform" }
                Val { text: Diag.platformName }

                Key { text: "screen" }
                Val { text: Diag.screenName + "   " + Diag.screenGeometry }

                Key { text: "physical" }
                Val { text: Diag.physicalSize + "   dpr " + Diag.devicePixelRatio.toFixed(2) }

                Key { text: "EGLFS_ROTATION env" }
                Val {
                    text: Diag.eglfsRotationEnv
                    color: (Diag.eglfsRotationEnv !== "(not set)" && !Diag.screenIsPortrait)
                           ? "#ff4d4d" : "white"
                }

                Key { text: "Qt sees screen as" }
                Val { text: Diag.screenIsPortrait ? "portrait" : "landscape" }

                Key { text: "canvas" }
                Val {
                    text: Diag.canvasWidth + " × " + Diag.canvasHeight
                          + "   rotation " + Diag.rotateDeg + "°"
                }

                Key { text: "power backend" }
                Val { text: Diag.backendName }

                Key { text: "state read back" }
                Val { text: Diag.lastReadBack }
            }

            Rectangle { width: parent.width; height: 2; color: "#333333" }

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "KEYS   5 toggle power   ·   r rotate 90°   ·   f fit   ·   q quit\n"
                      + "Type them in the ssh session, or on a keyboard plugged into the Pi."
                color: "#ffb000"
                font.pixelSize: 26
                font.weight: Font.Medium
                lineHeight: 1.35
            }

            Rectangle { width: parent.width; height: 2; color: "#333333" }

            // Greyscale ramp: judge how much of it survives the mirror film.
            // Per CLAUDE.md the film transmits ~30%, so expect the dark end to
            // disappear entirely — which is why the UI rules ban mid-greys.
            Column {
                width: parent.width
                spacing: 8
                Text {
                    text: "GREY RAMP — how many steps can you still tell apart?"
                    color: "#778899"
                    font.pixelSize: 24
                }
                Row {
                    Repeater {
                        model: 10
                        delegate: Rectangle {
                            id: rampCell
                            required property int index
                            readonly property real level: (rampCell.index + 1) / 10
                            width: (canvas.width - 160) / 10
                            height: 64
                            color: Qt.rgba(rampCell.level, rampCell.level, rampCell.level, 1.0)
                            Text {
                                anchors.centerIn: parent
                                text: Math.round(rampCell.level * 100)
                                color: rampCell.level < 0.55 ? "white" : "black"
                                font.pixelSize: 20
                            }
                        }
                    }
                }
            }
        }
    }

    // Shown only when the canvas overflows, anchored to the *window* so it
    // stays readable even while the canvas itself is clipped.
    Text {
        visible: !canvas.fitsNatively && !Diag.fitToWindow
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 12
        text: "canvas clipped — try --rotate 90"
        color: "#ff4d4d"
        font.pixelSize: 22
        font.weight: Font.DemiBold
    }

    // ======================================================================
    // Simulated blank, used by the "overlay" backend.
    //
    // On GNOME/KDE a client cannot power down an output, so off-device this is
    // what "display off" looks like. Note what it demonstrates about the real
    // build: the panel here is black but still lit, which through 30%
    // transmission mirror film reads as a visible grey rectangle. That is
    // exactly the failure mode the S1 hardware test has to rule out.
    //
    // The fade is deliberate -- it is a first look at the sleep transition
    // described in PLAN.md 2 (fade to black, THEN cut power).
    // ======================================================================
    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: Diag.simulatedOff ? 1.0 : 0.0
        visible: opacity > 0.0

        Behavior on opacity {
            NumberAnimation { duration: 600; easing.type: Easing.OutCubic }
        }

        Text {
            anchors.centerIn: parent
            text: "simulated blank\n(backlight is still on — this is why S1 must be run on the Pi)"
            horizontalAlignment: Text.AlignHCenter
            color: "#221a00"
            font.pixelSize: 18
            lineHeight: 1.4
        }
    }
}
