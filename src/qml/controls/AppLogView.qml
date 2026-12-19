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
        radius: 0
        color: Theme.surface
        border.width: 0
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
            x: Theme.pageMargin
            y: Theme.gapMedium
            width: Math.max(0, view.width - Theme.pageMargin * 2)
            height: implicitHeight
            text: root.text
            textFormat: TextEdit.RichText
            readOnly: true
            selectByMouse: !Theme.touch
            wrapMode: TextEdit.WrapAnywhere
            font.family: "JetBrains Mono"
            font.pixelSize: Theme.fontSmall
            color: Theme.text
            selectionColor: Theme.accentFill
            selectedTextColor: Theme.accentForeground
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
