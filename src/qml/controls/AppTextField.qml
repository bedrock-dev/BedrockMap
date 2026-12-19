import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

TextField {
    id: root

    implicitWidth: Theme.ui(160)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.gapMedium
    rightPadding: Theme.gapMedium
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    font.pixelSize: Theme.fontMedium
    color: Theme.text
    placeholderTextColor: Theme.muted
    selectionColor: Theme.accentFill
    selectedTextColor: Theme.accentForeground
    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: root.activeFocus ? Theme.focusBorderWidth : 0
        border.color: Theme.accent
        opacity: root.enabled ? 1.0 : 0.5
    }
}
