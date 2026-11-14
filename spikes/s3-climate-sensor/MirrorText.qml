import QtQuick
import SpikeClimate

// Text with the spike's defaults: near-white Barlow Medium, or SemiBold with
// `strong`. Family and weight are set together so the DejaVu fallback still
// gets two distinct weights.
Text {
    property bool strong: false

    color: Theme.text
    font.family: strong ? Theme.strongFamily : Theme.textFamily
    font.weight: strong ? Font.DemiBold : Font.Medium
}
