import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// One zone of the layout, with its share of the wake reveal (PLAN.md §2):
// when `revealed` turns true, the content fades in and rises
// Theme.revealRise px, after `order` x Theme.revealStagger ms. Turning it
// false resets the content at once -- Main only does that after the scene
// has faded to black, so nobody sees it.
//
// Animators, not NumberAnimations: they run on the render thread, so a fetch
// result landing mid-reveal can't make it stutter. They animate opacity and
// the content's own y, never the zone's size, so nothing reflows.
// ---------------------------------------------------------------------------
Item {
    id: zone

    required property int order
    property bool revealed: false
    default property alias content: body.data

    width: parent ? parent.width : 0

    Item {
        id: body
        width: zone.width
        height: zone.height
        opacity: 0
        y: Theme.revealRise
    }

    onRevealedChanged: {
        if (revealed) {
            reveal.restart();
        } else {
            reveal.stop();
            body.opacity = 0;
            body.y = Theme.revealRise;
        }
    }

    SequentialAnimation {
        id: reveal
        PauseAnimation { duration: zone.order * Theme.revealStagger }
        ParallelAnimation {
            OpacityAnimator {
                target: body; from: 0; to: 1
                duration: Theme.durationMedium; easing.type: Easing.OutCubic
            }
            YAnimator {
                target: body; from: Theme.revealRise; to: 0
                duration: Theme.durationMedium; easing.type: Easing.OutCubic
            }
        }
    }
}
