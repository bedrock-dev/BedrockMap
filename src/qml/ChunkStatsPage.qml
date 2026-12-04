pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "controls"

Item {
    id: root
    property var controller
    property int pendingExportRow: -1
    readonly property var statistics: controller ? controller.statistics : []
    readonly property bool narrowLayout: width < Theme.ui(420)
    readonly property real sizeColumnWidth: 58
    readonly property real hashColumnWidth: 72
    readonly property real actionColumnWidth: 148

    function openExportDialog(row, name) {
        root.pendingExportRow = row
        const fileName = FileDialogSupport.sanitizedFileName(name, "chunk-statistic")
        exportDialog.selectedFile = FileDialogSupport.selectedUrlWithSuffix(exportDialog, fileName, "bin")
        exportDialog.open()
    }

    FileUrlDialog {
        id: exportDialog
        title: qsTr("Export binary data")
        fileMode: FileDialog.SaveFile
        nameFilters: FileDialogSupport.binaryFilters
        onAccepted: {
            const row = root.pendingExportRow
            root.pendingExportRow = -1
            if (!root.controller || !root.controller.exportStatistic(row, selectedUrl))
            AppErrorReporter.report(qsTr("Export failed"), root.controller)
            else
            App.notifications.info(qsTr("Export successful"))
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.gapTiny

        Item {
            visible: !root.narrowLayout && root.statistics.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: 28

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.gapSmall
                anchors.rightMargin: Theme.gapSmall
                spacing: Theme.gapMedium

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: qsTr("Name")
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
                Text {
                    Layout.minimumWidth: root.sizeColumnWidth
                    Layout.preferredWidth: root.sizeColumnWidth
                    Layout.maximumWidth: root.sizeColumnWidth
                    text: qsTr("Size")
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                }
                Text {
                    Layout.minimumWidth: root.hashColumnWidth
                    Layout.preferredWidth: root.hashColumnWidth
                    Layout.maximumWidth: root.hashColumnWidth
                    text: qsTr("Hash")
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                    horizontalAlignment: Text.AlignLeft
                    verticalAlignment: Text.AlignVCenter
                }
                Text {
                    Layout.minimumWidth: root.actionColumnWidth
                    Layout.preferredWidth: root.actionColumnWidth
                    Layout.maximumWidth: root.actionColumnWidth
                    text: qsTr("Actions")
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Rectangle {
            visible: !root.narrowLayout && root.statistics.length > 0
            Layout.fillWidth: true
            implicitHeight: Theme.hairline
            color: Theme.border
        }

        ListView {
            id: statsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: root.statistics
            currentIndex: -1
            keyNavigationEnabled: false
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            spacing: 0
            ScrollBar.vertical: AppScrollBar {}

            delegate: Item {
                id: statRow
                required property int index
                required property var modelData

                width: statsList.width
                height: root.narrowLayout ? narrowCol.implicitHeight + Theme.gapSmall * 2 : Math.max(36, Theme.controlHeight
                                                                                                     + Theme.gapSmall
                                                                                                     * 2)

                Rectangle {
                    visible: statRow.index > 0
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: Theme.hairline
                    color: Theme.border
                }

                RowLayout {
                    visible: !root.narrowLayout
                    anchors.fill: parent
                    anchors.leftMargin: Theme.gapSmall
                    anchors.rightMargin: Theme.gapSmall
                    spacing: Theme.gapMedium

                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: statRow.modelData.name
                        color: Theme.text
                        font.pixelSize: Theme.fontMedium
                        elide: Text.ElideMiddle
                        verticalAlignment: Text.AlignVCenter
                    }
                    Text {
                        Layout.minimumWidth: root.sizeColumnWidth
                        Layout.preferredWidth: root.sizeColumnWidth
                        Layout.maximumWidth: root.sizeColumnWidth
                        text: String(statRow.modelData.size)
                        color: Theme.muted
                        font.pixelSize: Theme.fontSmall
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                    }
                    Text {
                        Layout.minimumWidth: root.hashColumnWidth
                        Layout.preferredWidth: root.hashColumnWidth
                        Layout.maximumWidth: root.hashColumnWidth
                        text: statRow.modelData.hash
                        color: Theme.muted
                        font.family: "JetBrains Mono"
                        font.pixelSize: Theme.fontSmall
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignLeft
                        verticalAlignment: Text.AlignVCenter
                    }
                    RowLayout {
                        Layout.minimumWidth: root.actionColumnWidth
                        Layout.preferredWidth: root.actionColumnWidth
                        Layout.maximumWidth: root.actionColumnWidth
                        spacing: Theme.gapSmall
                        AppButton {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: qsTr("View binary")
                            compact: true
                            onClicked: {}
                        }
                        AppButton {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: qsTr("Export")
                            compact: true
                            onClicked: root.openExportDialog(statRow.modelData.index, statRow.modelData.name)
                        }
                    }
                }

                ColumnLayout {
                    id: narrowCol
                    visible: root.narrowLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.gapTiny
                    anchors.rightMargin: Theme.gapTiny
                    spacing: Theme.gapTiny

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.gapSmall
                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: statRow.modelData.name
                            color: Theme.text
                            font.pixelSize: Theme.fontMedium
                            elide: Text.ElideMiddle
                        }
                        Text {
                            text: String(statRow.modelData.size) + " B · " + statRow.modelData.hash
                            color: Theme.muted
                            font.family: "JetBrains Mono"
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.gapSmall
                        Item {
                            Layout.fillWidth: true
                        }
                        AppButton {
                            text: qsTr("View binary")
                            compact: true
                            onClicked: {}
                        }
                        AppButton {
                            text: qsTr("Export")
                            compact: true
                            onClicked: root.openExportDialog(statRow.modelData.index, statRow.modelData.name)
                        }
                    }
                }
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: root.statistics.length === 0 && !(root.controller && root.controller.loading)
        text: qsTr("No chunk statistics")
        color: Theme.muted
        font.pixelSize: Theme.fontMedium
    }
}
