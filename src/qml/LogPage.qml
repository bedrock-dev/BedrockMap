import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "controls"

Control {
    id: page
    font.pixelSize: Theme.fontMedium
    palette.window: Theme.surface
    palette.base: Theme.surface
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.button: Theme.surfaceAlt
    palette.buttonText: Theme.text
    palette.highlight: Theme.accentFill
    palette.highlightedText: Theme.accentForeground
    palette.placeholderText: Theme.muted

    function openLogExport() {
        const existingName = App.logs.viewFileName
        const timestamp = Qt.formatDateTime(new Date(), "yyyyMMdd-HHmmss")
        const fileName = existingName.length > 0 ? existingName : "BedrockMap-logs-" + timestamp + ".log"
        exportDialog.selectedFile = FileDialogSupport.selectedUrl(exportDialog, fileName)
        exportDialog.open()
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }
    FileUrlDialog {
        id: exportDialog
        title: qsTr("Export logs")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "log"
        nameFilters: FileDialogSupport.logFilters
        onAccepted: {
            if (!App.logs.save(selectedUrl))
                AppErrorReporter.report(qsTr("Export failed"), App.logs)
            else
                App.notifications.info(qsTr("Export successful"))
        }
    }
    HistoryLogDialog {
        id: historyDialog
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageMargin
            Layout.rightMargin: Theme.pageMargin
            Layout.topMargin: Theme.gapMedium
            Layout.bottomMargin: Theme.gapMedium
            spacing: Theme.gapSmall
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gapSmall
                AppTextField {
                    id: search
                    Layout.fillWidth: true
                    Layout.minimumWidth: 60
                    placeholderText: qsTr("Search logs")
                    text: App.logs.filter
                    onTextEdited: searchDelay.restart()
                    Timer {
                        id: searchDelay
                        interval: 200
                        onTriggered: App.logs.filter = search.text
                    }
                }
                AppComboBox {
                    Layout.preferredWidth: Theme.ui(136)
                    model: [qsTr("All levels"), qsTr("Info and above"), qsTr("Warnings and above"), qsTr("Errors")]
                    currentIndex: App.logs.minimumLevel
                    onActivated: App.logs.minimumLevel = currentIndex
                }
            }
            GridLayout {
                readonly property bool stackedActions: page.width < Theme.ui(460)
                Layout.fillWidth: true
                columns: stackedActions ? 1 : 2
                columnSpacing: Theme.gapSmall
                rowSpacing: Theme.gapTiny
                AppCheckBox {
                    text: qsTr("Show prefix")
                    checked: App.logs.showPrefix
                    onToggled: App.logs.showPrefix = checked
                }
                Flow {
                    Layout.fillWidth: true
                    layoutDirection: parent.stackedActions ? Qt.LeftToRight : Qt.RightToLeft
                    spacing: Theme.gapSmall
                    AppButton {
                        text: App.logs.viewingHistory ? qsTr("Return to current log") : qsTr("View historical log")
                        compact: true
                        onClicked: {
                            if (App.logs.viewingHistory)
                                App.logs.showCurrentLog()
                            else
                                historyDialog.open()
                        }
                    }
                    AppButton {
                        text: qsTr("Copy")
                        compact: true
                        enabled: App.logs.viewHtml.length > 0
                        onClicked: App.logs.copyAll()
                        tooltip: qsTr("Copy displayed logs")
                    }
                    AppButton {
                        text: qsTr("Export")
                        compact: true
                        enabled: App.logs.logFile.length > 0 || App.logs.storedCount > 0
                        onClicked: page.openLogExport()
                        tooltip: qsTr("Export the complete log file")
                    }
                    AppButton {
                        text: qsTr("Clear")
                        compact: true
                        visible: !App.logs.viewingHistory
                        enabled: App.logs.storedCount > 0
                        onClicked: App.logs.clear()
                        tooltip: qsTr("Clear the view; keep the log file")
                    }
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Theme.hairline
            color: Theme.border
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            AppLogView {
                id: logView
                anchors.fill: parent
                text: App.logs.viewHtml
            }
            Text {
                anchors.centerIn: parent
                visible: !App.logs.viewingHistory && App.logs.count === 0
                text: App.logs.storedCount > 0 ? qsTr("No matching logs") : qsTr("No logs")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Theme.hairline
            color: Theme.border
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: !App.logs.viewingHistory
            Layout.leftMargin: Theme.pageMargin
            Layout.rightMargin: Theme.pageMargin
            Layout.topMargin: Theme.gapSmall
            Layout.bottomMargin: Theme.gapSmall
            spacing: Theme.gapTiny
            Label {
                Layout.fillWidth: true
                text: qsTr("%1 displayed / %2 retained | %3 older entries omitted").arg(App.logs.count).arg(
                          App.logs.storedCount).arg(App.logs.omittedCount)
                color: Theme.muted
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                text: App.logs.logFile
                color: Theme.muted
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideMiddle
                AppToolTip {
                    text: App.logs.logFile
                    shown: pathHover.hovered
                }
                HoverHandler {
                    id: pathHover
                }
            }
        }
    }
    Connections {
        target: App.logs
        function onCountChanged() {
            if (!App.logs.viewingHistory && logView.followTail)
                logView.scrollToEnd()
        }
        function onShowPrefixChanged() {
            if (logView.followTail)
                logView.scrollToEnd()
        }
        function onViewChanged() {
            logView.followTail = true
            logView.scrollToEnd()
        }
    }
}
