import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic.impl
import QtQuick.Layouts

TextEdit {
    id: root
    property alias placeholderText: hint.text

    Layout.preferredWidth: Theme.ui(170)
    Layout.preferredHeight: Math.max(Theme.ui(72), Theme.controlHeight)
    padding: Theme.gapMedium
    activeFocusOnTab: true
    clip: true
    font.pixelSize: Theme.fontMedium
    color: Theme.text
    selectionColor: Theme.accentFill
    selectedTextColor: Theme.accentForeground
    wrapMode: TextEdit.Wrap
    // Qt uses the press state to preserve Android IME selections on touch release.
    selectByMouse: true
    ContextMenu.menu: Theme.touch ? null : editMenu
    TextEditingContextMenu {
        id: editMenu
        editor: root
    }
    Text {
        id: hint
        visible: !root.length && !root.preeditText.length
        x: root.leftPadding
        y: root.topPadding
        width: Math.max(0, root.width - x - root.rightPadding)
        wrapMode: Text.Wrap
        font: root.font
        color: Theme.muted
        textFormat: Text.PlainText
    }
    Rectangle {
        anchors.fill: parent
        z: -1
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: root.activeFocus ? Theme.focusBorderWidth : 0
        border.color: Theme.accent
        opacity: root.enabled ? 1.0 : 0.5
    }
}
