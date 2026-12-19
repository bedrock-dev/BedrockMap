import BedrockMap 1.0
import QtQuick
import QtQuick.Layouts
import "controls"

Rectangle {
    id: root
    property var controller
    property var sessionSettings: App.runtimeSettings
    property bool headerVisible: true
    readonly property string headerTitle: qsTr("Current area · 3D")
    signal closeRequested

    color: Theme.surface
    border.width: 0

    Rectangle {
        visible: root.headerVisible
        width: Theme.hairline
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        color: Theme.border
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        AppTitleBar {
            visible: root.headerVisible
            embedded: true
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            title: root.headerTitle
            leftInset: Theme.gapLarge
            rightInset: Theme.gapMedium
            actions: [
                AppIconButton {
                    iconName: "close"
                    label: qsTr("Close 3D view")
                    buttonSize: Theme.iconButtonSmallSize
                    onClicked: root.closeRequested()
                }
            ]
        }

        VoxelPreview {
            sessionSettings: root.sessionSettings
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
        }
    }
}
