pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// One stop, 180 px: a 44 px header (pictogram, name, walk time) and two
// departure rows.
//
// `departures` is a model with DepartureRow's roles, ordered by time, and may
// hold more than two: only the first two are visible. When the first becomes
// unreachable the adapter removes it, and the ListView animates it out while
// the next one slides up -- the roll-off of PLAN.md §2. That only works with
// incremental row signals (beginRemoveRows), never with a model reset.
// ---------------------------------------------------------------------------
Item {
    id: card

    required property string label
    required property string product
    required property int walkSeconds
    required property var departures

    property bool animate: true

    height: Theme.stopCardHeight

    ProductPictogram {
        id: pictogram
        y: (Theme.stopHeaderHeight - height) / 2
        product: card.product
    }

    MirrorText {
        anchors.left: pictogram.right
        anchors.leftMargin: 14
        anchors.right: walk.left
        anchors.rightMargin: 14
        y: 34.8 - baselineOffset
        elide: Text.ElideRight
        text: card.label
        font.pixelSize: 32
        font.weight: Font.DemiBold
    }

    Row {
        id: walk
        anchors.right: parent.right
        height: Theme.stopHeaderHeight
        spacing: 8

        LineIcon {
            anchors.verticalCenter: parent.verticalCenter
            size: 26
            color: Theme.textSecondary
            path: "M15 4a2 2 0 1 1-4 0a2 2 0 1 1 4 0z"
                + "M9.5 21l2.5-6.5 3 3V21M12 14.5l1-5.5M13 9l3 3.5h3M13 9l-4.5 2.5-1 3.5"
        }
        MirrorText {
            y: 32.4 - baselineOffset
            text: Math.round(card.walkSeconds / 60) + " min walk"
            color: Theme.textSecondary
            font.pixelSize: 26
        }
    }

    ListView {
        y: Theme.stopHeaderHeight
        width: card.width
        height: 2 * Theme.departureRowHeight
        clip: true
        interactive: false
        model: card.departures

        delegate: DepartureRow {
            width: ListView.view.width
            animate: card.animate
        }

        remove: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; to: 0; duration: Theme.durationFast }
                NumberAnimation {
                    property: "y"; to: -Theme.departureRowHeight / 3
                    duration: Theme.durationFast; easing.type: Easing.OutCubic
                }
            }
        }
        displaced: Transition {
            NumberAnimation { property: "y"; duration: Theme.durationMedium; easing.type: Easing.OutCubic }
        }
    }
}
