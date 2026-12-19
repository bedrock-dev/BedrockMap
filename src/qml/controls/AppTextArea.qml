import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

TextArea {
    id: root

    implicitWidth: Theme.ui(170)
    implicitHeight: Math.max(Theme.ui(72), Theme.controlHeight)
    font.pixelSize: Theme.fontMedium
    color: Theme.text
    placeholderTextColor: Theme.muted
    selectionColor: Theme.accentFill
    selectedTextColor: Theme.accentForeground
    wrapMode: TextEdit.Wrap
    selectByMouse: true
    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: root.activeFocus ? Theme.focusBorderWidth : 0
        border.color: Theme.accent
        opacity: root.enabled ? 1.0 : 0.5
    }
}
