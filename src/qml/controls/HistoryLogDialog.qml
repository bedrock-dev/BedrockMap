pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialog {
    id: root
    property int selectedHistoryIndex: -1

    title: qsTr("View historical log")
    preferredWidth: Theme.ui(360)
    preferredHeight: Theme.ui(420)
    onOpened: {
        selectedHistoryIndex = -1
        App.logs.refreshHistoricalLogs()
    }

    contentItem: ColumnLayout {
        spacing: Theme.gapMedium

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusMedium
            color: Theme.surfaceAlt
            border.width: 0

            ListView {
                id: historyList
                anchors.fill: parent
                anchors.margins: Theme.gapSmall
                clip: true
                spacing: Theme.gapTiny
                model: App.logs.historicalLogs
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: AppEdgeScrollBar {
                    view: historyList
                }

                delegate: ItemDelegate {
                    id: historyRow
                    required property int index
                    required property string modelData

                    width: ListView.view.width
                    height: Math.max(32, Theme.controlHeight)
                    highlighted: root.selectedHistoryIndex === index
                    onClicked: root.selectedHistoryIndex = index

                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: historyRow.highlighted ? Theme.accentSoft : historyRow.hovered ? Theme.surface :
                                                                                                "transparent"

                        border.width: 0
                    }

                    contentItem: Text {
                        leftPadding: Theme.gapMedium
                        rightPadding: Theme.gapMedium
                        text: historyRow.modelData
                        color: Theme.text
                        font.family: "JetBrains Mono"
                        font.pixelSize: Theme.fontMedium
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: App.logs.historicalLogs.length === 0
                text: qsTr("No historical logs")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapMedium
            AppButton {
                text: qsTr("Clear")
                danger: true
                enabled: App.logs.historicalLogs.length > 0
                onClicked: clearLogsDialog.open()
            }
            Item {
                Layout.fillWidth: true
            }
            AppButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            AppButton {
                text: qsTr("OK")
                primary: true
                enabled: root.selectedHistoryIndex >= 0
                onClicked: {
                    if (App.logs.openHistoricalLog(root.selectedHistoryIndex))
                    root.close()
                    else
                    AppErrorReporter.report(qsTr("Could not open historical log"), App.logs)
                }
            }
        }
    }

    ConfirmDialog {
        id: clearLogsDialog
        title: qsTr("Clear historical logs")
        message: qsTr("Delete all historical logs?")
        confirmText: qsTr("Clear")
        danger: true
        onConfirmed: {
            App.logs.clearHistoricalLogs()
            root.selectedHistoryIndex = -1
            if (App.logs.error.length > 0)
            AppErrorReporter.report(qsTr("Clear failed"), App.logs)
        }
    }
}
