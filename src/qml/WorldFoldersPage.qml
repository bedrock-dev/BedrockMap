pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "controls"

Item {
    id: page

    readonly property var customScanErrors: {
        const errors = Object.create(null)
        for (const source of App.worlds.sources) {
            if (source.scanError.length) {
                for (const path of source.customPaths)
                errors[path] = source.scanError
            }
        }
        return errors
    }

    function copyPath(path) {
        clipboardText.text = path
        clipboardText.selectAll()
        clipboardText.copy()
        clipboardText.clear()
        App.notifications.info(qsTr("Path copied."))
    }

    TextEdit {
        id: clipboardText
        visible: false
        textFormat: TextEdit.PlainText
    }

    component FolderRow: AppCard {
        id: row
        required property string folderPath
        required property bool editable
        property string sourceLabel: ""
        property string scanError: ""

        Layout.fillWidth: true
        implicitHeight: rowContent.implicitHeight + Theme.gapMedium * 2

        RowLayout {
            id: rowContent
            anchors.fill: parent
            anchors.margins: Theme.gapMedium
            spacing: Theme.gapSmall

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: Theme.gapTiny

                Text {
                    Layout.fillWidth: true
                    visible: row.sourceLabel.length > 0
                    text: row.sourceLabel
                    color: Theme.muted
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                Text {
                    Layout.fillWidth: true
                    text: row.folderPath
                    color: Theme.text
                    font.pixelSize: Theme.fontMedium
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    visible: row.scanError.length > 0
                    text: qsTr("Could not scan this folder. %1").arg(row.scanError)
                    color: Theme.danger
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
            }
            AppIconButton {
                buttonSize: Theme.iconButtonSmallSize
                iconName: "close"
                label: qsTr("Remove")
                Accessible.description: row.folderPath
                visible: row.editable
                onClicked: {
                    const error = App.settings.removeCustomWorldPath(row.folderPath)
                    if (error.length)
                    App.notifications.error(error)
                }
            }
            AppIconButton {
                buttonSize: Theme.iconButtonSmallSize
                iconName: "nbt_editor"
                label: qsTr("Edit")
                Accessible.description: row.folderPath
                visible: row.editable
                onClicked: pathDialog.openFor(row.folderPath)
            }
            AppIconButton {
                buttonSize: Theme.iconButtonSmallSize
                iconName: "layers"
                label: qsTr("Copy")
                Accessible.description: row.folderPath
                onClicked: page.copyPath(row.folderPath)
            }
        }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        horizontalPadding: Theme.pageMargin
        verticalPadding: Theme.gapMedium
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical: AppScrollBar {}

        ColumnLayout {
            width: scroll.availableWidth
            spacing: Theme.gapSmall

            Text {
                text: qsTr("Custom")
                color: Theme.text
                font.pixelSize: Theme.fontLarge
            }
            Repeater {
                model: App.settings.customWorldPaths
                delegate: FolderRow {
                    required property string modelData
                    folderPath: modelData
                    editable: true
                    scanError: page.customScanErrors[folderPath] ?? ""
                }
            }
            AppButton {
                Layout.alignment: Qt.AlignRight
                compact: true
                primary: true
                enabled: !App.settings.customWorldPathSaving
                text: qsTr("Add folder")
                onClicked: pathDialog.openFor("")
            }
            AppButton {
                id: builtIn
                Layout.fillWidth: true
                Layout.topMargin: Theme.gapSmall
                checkable: true
                active: checked
                text: checked ? qsTr("Hide built-in folders") : qsTr("Show built-in folders")
            }
            Repeater {
                model: builtIn.checked ? App.worlds.sources : []
                delegate: FolderRow {
                    required property var modelData
                    visible: !modelData.removable
                    folderPath: modelData.path
                    editable: false
                    sourceLabel: qsTranslate("WorldSource", modelData.label)
                }
            }
        }
    }

    FolderDialog {
        id: picker
        title: qsTr("Choose world folder")
        onAccepted: pathInput.text = String(selectedFolder)
    }

    AppDialog {
        id: pathDialog
        property string existingPath: ""
        property string error: ""

        title: existingPath.length ? qsTr("Edit folder path") : qsTr("Add folder")
        preferredWidth: Theme.touch && parent ? parent.width : Theme.ui(460)
        y: parent ? (Theme.touch ? parent.height - height : Math.round((parent.height - height) / 2)) : 0
        closePolicy: App.settings.customWorldPathSaving ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: if (!Theme.touch)
        pathInput.forceActiveFocus()

        function openFor(path) {
            existingPath = path
            pathInput.text = path
            error = ""
            open()
        }

        Connections {
            target: App.settings
            function onCustomWorldPathSaved(error) {
                if (!pathDialog.opened)
                    return
                if (error.length)
                    pathDialog.error = error
                else
                    pathDialog.close()
            }
        }

        contentItem: ScrollView {
            id: editScroll
            implicitHeight: editContent.implicitHeight
            contentWidth: availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical: AppScrollBar {}

            ColumnLayout {
                id: editContent
                width: editScroll.availableWidth
                spacing: Theme.gapMedium

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gapSmall

                    AppTextArea {
                        id: pathInput
                        enabled: !App.settings.customWorldPathSaving
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredWidth: 0
                        Layout.preferredHeight: Math.max(implicitHeight, contentHeight + topPadding + bottomPadding)
                        placeholderText: Qt.platform.os === "android" && App.settings.externalStorageDirectory.length
                                         ? App.settings.externalStorageDirectory + "/…" : Accessible.name
                        inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
                        Accessible.name: qsTr("Absolute path to a folder containing worlds")
                        onTextChanged: pathDialog.error = ""
                    }
                    AppButton {
                        Layout.alignment: Qt.AlignTop
                        compact: true
                        visible: !Theme.touch
                        enabled: !App.settings.customWorldPathSaving
                        text: qsTr("Browse…")
                        onClicked: picker.open()
                    }
                }
                Text {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: pathDialog.error
                    color: Theme.danger
                    font.pixelSize: Theme.fontMedium
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    spacing: Theme.gapSmall

                    AppButton {
                        compact: true
                        enabled: !App.settings.customWorldPathSaving
                        text: qsTr("Cancel")
                        onClicked: pathDialog.close()
                    }
                    AppButton {
                        compact: true
                        primary: true
                        enabled: !App.settings.customWorldPathSaving
                        text: App.settings.customWorldPathSaving ? qsTr("Checking…") : qsTr("Confirm")
                        onClicked: App.settings.setCustomWorldPath(pathDialog.existingPath, pathInput.text)
                    }
                }
            }
        }
    }
}
