import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

CheckBox {
    id: root
    property bool wrapText: false

    implicitHeight: Math.max(Theme.controlHeight, implicitContentHeight + topPadding + bottomPadding)
    font.pixelSize: Theme.fontMedium
    spacing: Theme.gapMedium
    contentItem: Text {
        leftPadding: root.indicator.width + root.spacing
        text: root.text
        color: root.enabled ? Theme.text : Theme.muted
        font: root.font
        verticalAlignment: Text.AlignVCenter
        wrapMode: root.wrapText ? Text.Wrap : Text.NoWrap
    }
    indicator: Rectangle {
        x: root.leftPadding
        y: parent.height / 2 - height / 2
        width: Theme.checkBoxSize
        height: width
        radius: Theme.radiusSmall
        color: root.checked ? Theme.accent : Theme.surfaceAlt
        border.width: root.checked ? 0 : Theme.hairline
        border.color: Theme.border
        Text {
            anchors.centerIn: parent
            visible: root.checked
            text: "✓"
            color: Theme.onAccent
            font.pixelSize: Theme.fontSmall
        }
    }
}
