pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// Text whose changes are visible (PLAN.md §2): the old value slides up and
// fades out while the new one rises in from below. "Countdown tick" uses
// that; `travel: 0` turns it into the plain cross-fade of "Value updates".
//
// `animate: false` swaps instantly. Bind it to `awake`, so a value that
// changes behind a dark panel doesn't start an animation nobody sees.
//
// Set font and colour through the properties below, not on the inner Texts:
// there are two of them, and both must look the same.
// ---------------------------------------------------------------------------
Item {
    id: root

    property string text
    property color color: Theme.text
    property int pixelSize: 40
    property int weight: Font.Medium
    property string family: Theme.family
    property real letterSpacing: 0
    property int horizontalAlignment: Text.AlignLeft
    // How far the values move, as a fraction of the height.
    property real travel: 0.35
    property bool animate: true

    implicitWidth: incoming.implicitWidth
    implicitHeight: incoming.implicitHeight
    // At rest the incoming text sits at y 0, so its baseline is the item's.
    baselineOffset: incoming.baselineOffset

    component Face: MirrorText {
        width: root.width
        horizontalAlignment: root.horizontalAlignment
        color: root.color
        font.family: root.family
        font.pixelSize: root.pixelSize
        font.weight: root.weight
        font.letterSpacing: root.letterSpacing
    }

    Face {
        id: outgoing
        opacity: 0
    }
    Face {
        id: incoming
    }

    Component.onCompleted: incoming.text = text

    onTextChanged: {
        if (text === incoming.text) {
            return;
        }
        outgoing.text = incoming.text;
        incoming.text = text;

        if (!animate || outgoing.text === "") {
            swap.stop();
            outgoing.opacity = 0;
            incoming.opacity = 1;
            incoming.y = 0;
            return;
        }
        swap.restart();
    }

    ParallelAnimation {
        id: swap
        OpacityAnimator { target: outgoing; from: 1; to: 0; duration: Theme.durationFast }
        YAnimator {
            target: outgoing; from: 0; to: -root.height * root.travel
            duration: Theme.durationFast; easing.type: Easing.OutCubic
        }
        OpacityAnimator { target: incoming; from: 0; to: 1; duration: Theme.durationFast }
        YAnimator {
            target: incoming; from: root.height * root.travel; to: 0
            duration: Theme.durationFast; easing.type: Easing.OutCubic
        }
    }
}
