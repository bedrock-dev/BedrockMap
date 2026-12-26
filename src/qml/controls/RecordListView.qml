pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppCard {
    id: root

    property var model
    property int currentIndex: -1
    property string title: qsTr("Records")
    property bool showTools: false
    property bool embedded: false
    // Shown in the title; hosts pass the unfiltered record count.
    property int recordCount: 0
    readonly property int visibleCount: root.model && root.model.count !== undefined ? root.model.count : 0

    signal recordActivated(int sourceIndex)
    function reveal(index) {
        if (index >= 0 && index < view.count)
            view.positionViewAtIndex(index, ListView.Contain)
    }

    signal toolsRequested

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.preferredWidth: 190
    radius: root.embedded ? Theme.radiusMedium : Theme.radiusLarge
    color: Theme.surface
    border.width: root.embedded ? 0 : Theme.borderWidth
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapMedium
        spacing: Theme.gapSmall

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapSmall

            Text {
                Layout.fillWidth: true
                text: root.title + " (" + root.recordCount + ")"
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
            }
            AppIconButton {
                visible: root.showTools
                iconName: "tools"
                label: qsTr("Select multiple records")
                buttonSize: Theme.iconButtonSmallSize
                Layout.preferredWidth: controlSize
                Layout.preferredHeight: controlSize
                onClicked: root.toolsRequested()
            }
        }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.rightMargin: -Theme.gapMedium
            clip: true
            model: root.model
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}

            delegate: Rectangle {
                id: recordRow
                required property int index
                required property string label
                required property string itemIcon
                required property int sourceIndex

                width: ListView.view.width - Theme.gapMedium
                height: Theme.menuItemHeight
                radius: Theme.radiusSmall
                readonly property bool current: recordRow.sourceIndex === root.currentIndex
                color: current ? Theme.accentSoft : (recordMouse.pressed ? Theme.surfaceAlt : "transparent")

                RecordLabel {
                    anchors.fill: parent
                    leftPadding: Theme.gapMedium
                    rightPadding: Theme.gapMedium
                    label: recordRow.label
                    icon: recordRow.itemIcon
                    textColor: recordRow.current ? Theme.accent : Theme.text
                    font.family: "JetBrains Mono"
                    font.pixelSize: Theme.fontMedium
                }

                MouseArea {
                    id: recordMouse
                    anchors.fill: parent
                    onClicked: root.recordActivated(recordRow.sourceIndex)
                }
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: root.visibleCount === 0
        text: qsTr("No records")
        color: Theme.muted
        font.pixelSize: Theme.fontMedium
    }
}
