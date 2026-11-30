import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialog {
    id: root
    title: qsTr("View historical log")
    preferredWidth: Theme.ui(360)
    preferredHeight: Theme.ui(420)
    onOpened: App.logs.refreshHistoricalLogs()

    contentItem: ColumnLayout {
        spacing: Theme.gapMedium

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusSmall
            color: Theme.surfaceAlt
            border.width: Theme.borderWidth
            border.color: Theme.border

            ListView {
                anchors.fill: parent
                anchors.margins: Theme.gapTiny
                clip: true
                spacing: Theme.gapTiny
                model: App.logs.historicalLogs
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: AppScrollBar {}

                delegate: ItemDelegate {
                    id: historyRow
                    required property int index
                    required property string modelData

                    width: ListView.view.width
                    height: 32
                    highlighted: ListView.isCurrentItem
                    onClicked: {
                        ListView.view.currentIndex = index
                        if (App.logs.openHistoricalLog(index))
                            root.close()
                        else
                            AppErrorReporter.report(qsTr("Could not open historical log"), App.logs)
                    }

                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: historyRow.highlighted ? Theme.accentSoft : historyRow.hovered ? Theme.surface :
                                                                                                "transparent"

                        border.width: historyRow.highlighted ? Theme.borderWidth : 0
                        border.color: Theme.accent
                    }

                    contentItem: Text {
                        leftPadding: Theme.gapMedium
                        rightPadding: Theme.gapMedium
                        text: modelData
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
            Item {
                Layout.fillWidth: true
            }
            AppButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            AppButton {
                text: qsTr("Clear")
                danger: true
                onClicked: clearLogsDialog.open()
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
            root.close()
            App.logs.clearHistoricalLogs()
            if (App.logs.error.length > 0)
                AppErrorReporter.report(qsTr("Clear failed"), App.logs)
        }
    }
}
