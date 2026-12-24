import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic.impl
import QtQuick.Layouts

TextInput {
    id: root
    property alias placeholderText: hint.text

    Layout.preferredWidth: Theme.ui(160)
    Layout.preferredHeight: Theme.controlHeight
    activeFocusOnTab: true
    clip: true
    leftPadding: Theme.gapMedium
    rightPadding: Theme.gapMedium
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    font.pixelSize: Theme.fontMedium
    color: Theme.text
    selectionColor: Theme.accentFill
    selectedTextColor: Theme.accentForeground
    ContextMenu.menu: Theme.touch ? null : editMenu
    TextEditingContextMenu {
        id: editMenu
        editor: root
    }
    Text {
        id: hint
        visible: !root.length && !root.preeditText.length
        x: root.leftPadding
        width: Math.max(0, root.width - x - root.rightPadding)
        height: root.height
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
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
