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
        color: root.checked ? Theme.accentFill : Theme.surfaceAlt
        border.width: Theme.hairline
        border.color: root.checked ? Theme.accent : Theme.border
        Text {
            anchors.centerIn: parent
            visible: root.checked
            text: "✓"
            color: Theme.accentForeground
            font.pixelSize: Theme.fontSmall
        }
    }
}
