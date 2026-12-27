pragma ComponentBehavior: Bound

import QtQuick

// ---------------------------------------------------------------------------
// One stop, 180 px: a 44 px header (pictogram, name, walk time) and two
// departure rows.
//
// Errors: with departures on screen, the message goes in the header between
// the name and the walk time; without any, it takes the rows' place.
//
// `departures` is a CDepartureModel with DepartureRow's roles, ordered by
// time, and may hold one row more than is visible. When the first becomes
// unreachable the model removes it, and the ListView animates it out while
// the next one slides up -- the roll-off of PLAN.md §2. That only works with
// incremental row signals (beginRemoveRows), never with a model reset.
// ---------------------------------------------------------------------------
Item {
    id: card

    required property string label
    required property string product        // empty: no pictogram
    required property int walkSeconds
    required property var departures
    required property int freshness
    required property string error

    property bool animate: true

    readonly property bool hasRows: rows.count > 0
    readonly property bool hasError: error !== ""

    height: Theme.stopCardHeight

    ProductPictogram {
        id: pictogram
        y: (Theme.stopHeaderHeight - height) / 2
        visible: card.product !== ""
        product: card.product
    }

    MirrorText {
        anchors.left: pictogram.visible ? pictogram.right : parent.left
        anchors.leftMargin: pictogram.visible ? 14 : 0
        anchors.right: headerError.visible ? headerError.left : walk.left
        anchors.rightMargin: 14
        y: 34.8 - baselineOffset
        elide: Text.ElideRight
        text: card.label
        font.pixelSize: 32
        font.weight: Font.DemiBold
    }

    MirrorText {
        id: headerError
        anchors.right: walk.visible ? walk.left : parent.right
        anchors.rightMargin: walk.visible ? 20 : 0
        y: 32.4 - baselineOffset
        width: Math.min(implicitWidth, card.width * 0.45)
        visible: card.hasError && card.hasRows
        elide: Text.ElideRight
        text: card.error
        color: Theme.critical
        font.pixelSize: 26
    }

    Row {
        id: walk
        anchors.right: parent.right
        height: Theme.stopHeaderHeight
        spacing: 8
        visible: card.walkSeconds > 0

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
        id: rows
        y: Theme.stopHeaderHeight
        width: card.width
        height: 2 * Theme.departureRowHeight    // 2: CDepartureModel::VISIBLE_ROWS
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

    // No departures to show: the error takes the rows' place.
    MirrorText {
        y: Theme.stopHeaderHeight + 12
        width: card.width
        visible: card.hasError && !card.hasRows
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        text: card.error
        color: Theme.critical
        font.pixelSize: 30
    }
}
