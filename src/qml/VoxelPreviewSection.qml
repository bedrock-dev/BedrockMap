import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

// Titled section used by each part of the voxel preview's control panel.
GroupBox {
    id: section
    property bool showTopDivider: true
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.alignment: Qt.AlignTop
    leftPadding: Theme.gapTiny
    rightPadding: Theme.gapTiny
    bottomPadding: Theme.gapTiny
    topPadding: (showTopDivider ? Theme.gapMedium : Theme.gapTiny) + implicitLabelHeight + spacing
    spacing: Theme.gapSmall
    label: Text {
        x: section.leftPadding
        y: section.showTopDivider ? Theme.gapMedium : Theme.gapTiny
        text: section.title
        color: Theme.text
        font.pixelSize: Theme.fontLarge
    }
    background: Item {
        Rectangle {
            visible: section.showTopDivider
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: Theme.hairline
            color: Theme.border
        }
    }
}
