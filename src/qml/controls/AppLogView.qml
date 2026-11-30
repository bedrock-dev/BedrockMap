import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

Control {
    id: root
    property string text
    property bool followTail: true

    function scrollToEnd() {
        Qt.callLater(function () {
            view.contentY = Math.max(0, view.contentHeight - view.height)
        })
    }

    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: Theme.borderWidth
        border.color: Theme.border
    }

    contentItem: Flickable {
        id: view
        clip: true
        contentWidth: width
        contentHeight: editor.height + Theme.gapMedium * 2
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AppScrollBar {}
        onMovementStarted: root.followTail = false

        TextEdit {
            id: editor
            x: Theme.gapMedium
            y: Theme.gapMedium
            width: view.width - Theme.gapMedium * 2
            height: implicitHeight
            text: root.text
            textFormat: TextEdit.RichText
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            font.family: "JetBrains Mono"
            font.pixelSize: Theme.fontSmall
            color: Theme.text
            selectionColor: Theme.accent
            selectedTextColor: Theme.onAccent
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: {
                if (editor.selectedText.length > 0)
                    contextMenu.popup()
            }
        }
    }

    AppMenu {
        id: contextMenu
        AppMenuItem {
            text: qsTr("Copy")
            enabled: editor.selectedText.length > 0
            onTriggered: editor.copy()
        }
    }

    onTextChanged: if (followTail)
                       scrollToEnd()
}
