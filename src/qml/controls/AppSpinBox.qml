import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

SpinBox {
    id: root

    readonly property bool splitButtons: Theme.touch
    readonly property real arrowWidth: Theme.spinBoxArrowWidth
    implicitWidth: Theme.ui(104)
    implicitHeight: Theme.controlHeight
    font.pixelSize: Theme.fontMedium
    editable: true
    contentItem: TextInput {
        text: root.textFromValue(root.value, root.locale)
        font: root.font
        color: Theme.text
        selectionColor: Theme.accentFill
        selectedTextColor: Theme.accentForeground
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        readOnly: !root.editable
        validator: root.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        leftPadding: root.splitButtons ? root.arrowWidth + Theme.gapTiny : Theme.gapSmall
        rightPadding: root.arrowWidth + Theme.gapTiny
    }
    up.indicator: Rectangle {
        x: root.width - root.arrowWidth
        y: 0
        width: root.arrowWidth
        height: root.splitButtons ? root.height : root.height / 2
        radius: root.splitButtons ? Theme.radiusMedium : Theme.radiusSmall
        color: root.up.pressed ? Theme.accentSoft : "transparent"
        Text {
            anchors.centerIn: parent
            text: "+"
            color: root.enabled ? (root.up.pressed ? Theme.accent : Theme.muted) : Theme.muted
            font.pixelSize: Theme.fontMedium
        }
    }
    down.indicator: Rectangle {
        x: root.splitButtons ? 0 : root.width - root.arrowWidth
        y: root.splitButtons ? 0 : root.height / 2
        width: root.arrowWidth
        height: root.splitButtons ? root.height : root.height / 2
        radius: root.splitButtons ? Theme.radiusMedium : Theme.radiusSmall
        color: root.down.pressed ? Theme.accentSoft : "transparent"
        Text {
            anchors.centerIn: parent
            text: "\u2212"
            color: root.enabled ? (root.down.pressed ? Theme.accent : Theme.muted) : Theme.muted
            font.pixelSize: Theme.fontMedium
        }
    }
    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: root.activeFocus ? Theme.focusBorderWidth : 0
        border.color: Theme.accent
        opacity: root.enabled ? 1.0 : 0.5
    }
}
