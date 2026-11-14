import QtQuick
import MirrorUi
import "Format.js" as Format

// Clock block, 260 px: the time large, date and active destination mode
// beneath ("Mon 19 Oct · Work").
Item {
    id: block

    property date now
    property string modeLabel
    property bool animate: true

    RollingText {
        // Baseline where the sketch's 196 px line box puts it; x -8 pulls the
        // first digit's side bearing back onto the page margin.
        x: -8
        y: 196 - baselineOffset
        text: Format.clock(block.now)
        pixelSize: 244
        letterSpacing: -6
        travel: 0          // a minute change cross-fades
        animate: block.animate
    }

    MirrorText {
        y: 252 - baselineOffset
        text: Format.day(block.now) + (block.modeLabel !== "" ? " · " + block.modeLabel : "")
        color: Theme.textSecondary
        font.pixelSize: 46
    }
}
