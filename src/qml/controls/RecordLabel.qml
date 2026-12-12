import BedrockMap 1.0
import QtQuick

Item {
    id: root

    property string label
    property string icon
    property real leftPadding: 0
    property real rightPadding: 0
    property color textColor: Theme.text
    property alias font: recordText.font
    readonly property bool hasIcon: icon.length > 0
    readonly property bool usesThemeIcon: hasIcon && !icon.startsWith("qrc:/")
    readonly property real iconSpace: hasIcon ? Theme.iconSmallSize + Theme.gapMedium : 0

    implicitHeight: Math.max(Theme.iconSmallSize, recordText.implicitHeight)
    implicitWidth: leftPadding + rightPadding + recordText.implicitWidth + iconSpace

    Row {
        anchors.fill: parent
        anchors.leftMargin: root.leftPadding
        anchors.rightMargin: root.rightPadding
        spacing: Theme.gapMedium

        AppIcon {
            id: themedIcon
            width: Theme.iconSmallSize
            height: width
            anchors.verticalCenter: parent.verticalCenter
            visible: root.usesThemeIcon
            name: visible ? root.icon : ""
            iconSize: width
            iconColor: root.textColor
        }
        Image {
            id: imageIcon
            width: Theme.iconSmallSize
            height: width
            anchors.verticalCenter: parent.verticalCenter
            visible: root.hasIcon && !root.usesThemeIcon
            source: visible ? root.icon : ""
            sourceSize.width: width * 2
            sourceSize.height: height * 2
            fillMode: Image.PreserveAspectFit
        }
        Text {
            id: recordText
            width: Math.max(0, parent.width - x)
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: root.textColor
            elide: Text.ElideRight
        }
    }
}
