import QtQuick
import MirrorUi

// Text with the mirror's defaults: near-white Barlow at weight 500, tabular
// figures so numbers don't jitter as they change, and plain text, since
// warning texts come from external APIs.
Text {
    color: Theme.text
    textFormat: Text.PlainText
    font.family: Theme.family
    font.weight: Font.Medium
    font.features: ({ "tnum": 1 })
}
