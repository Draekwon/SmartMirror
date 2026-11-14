pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// Departure board, 780 px: four stop cards in stable config order. Never
// sorted by urgency -- cards reshuffling under your eyes is noise; the Next
// Best bar carries the urgency (PLAN.md §2).
//
// Model roles: label, product, walkSeconds, departures (a model, see StopCard).
// ---------------------------------------------------------------------------
Column {
    id: board

    property var stops
    property bool animate: true

    spacing: Theme.cardGap

    Repeater {
        model: board.stops

        delegate: StopCard {
            width: board.width
            animate: board.animate
        }
    }
}
