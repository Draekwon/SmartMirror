pragma ComponentBehavior: Bound

import QtQuick
import MirrorUi

// ---------------------------------------------------------------------------
// Warnings, 200 px, fixed and always reserved: empty when there are none, so
// the board above never moves (PLAN.md §2). Two warnings per page; with more,
// pages change every Theme.warningPageMs with a quick fade -- paged, never a
// scrolling marquee.
//
// Model roles: tag ("DWD · UNTIL 21:00"), text, severity (0 info, 1 warn,
// 2 critical).
// ---------------------------------------------------------------------------
Item {
    id: list

    property var warnings
    property bool awake: true

    readonly property int pageSize: 2
    readonly property int pageCount: Math.ceil(repeater.count / pageSize)
    property int page: 0

    onPageCountChanged: {
        if (page >= pageCount) {
            page = 0;
        }
    }

    Column {
        id: pageColumn
        width: parent.width
        spacing: 16

        Repeater {
            id: repeater
            model: list.warnings

            delegate: Item {
                id: entry

                required property int index
                required property string tag
                required property string text
                required property int severity

                readonly property color tint: Theme.stateColor(severity, Theme.text)

                visible: Math.floor(index / list.pageSize) === list.page
                width: pageColumn.width
                height: 76

                LineIcon {
                    y: 4
                    size: 44
                    grid: 48
                    strokeWidth: 3.5
                    color: entry.tint
                    path: "M24 6L44 41H4z M24 19v10M24 34.5v.5"
                }
                MirrorText {
                    x: 62
                    y: 23.6 - baselineOffset
                    width: parent.width - x
                    elide: Text.ElideRight
                    text: entry.tag
                    color: entry.tint
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                    font.letterSpacing: 2
                }
                MirrorText {
                    x: 62
                    y: 63.6 - baselineOffset
                    width: parent.width - x
                    elide: Text.ElideRight
                    text: entry.text
                    font.pixelSize: 34
                }
            }
        }
    }

    MirrorText {
        anchors.right: parent.right
        y: list.height - 28 + 23.6 - baselineOffset
        visible: list.pageCount > 1
        text: (list.page + 1) + " / " + list.pageCount
        color: Theme.textSecondary
        font.pixelSize: 24
    }

    Timer {
        interval: Theme.warningPageMs
        repeat: true
        running: list.awake && list.pageCount > 1
        onTriggered: flip.restart()
    }

    SequentialAnimation {
        id: flip
        OpacityAnimator { target: pageColumn; to: 0; duration: Theme.durationFast }
        ScriptAction { script: list.page = (list.page + 1) % list.pageCount }
        OpacityAnimator { target: pageColumn; to: 1; duration: Theme.durationFast }
    }
}
