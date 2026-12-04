import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root
    property bool compact: false

    readonly property bool hot: hovered || pressed
    readonly property real horizontalTextPadding: root.compact ? Theme.gapMedium * 2 : Theme.ui(18)
    readonly property real visualHeight: root.height
    readonly property color backgroundColor: {
        if (root.checked || root.pressed)
            return Theme.accentSoft
        return root.hovered ? Qt.lighter(Theme.surfaceAlt, Theme.dark ? 1.15 : 0.96) : Theme.surfaceAlt
    }
    readonly property color labelColor: {
        if (root.checked)
            return Theme.accent
        return root.hot ? Theme.text : Theme.muted
    }

    implicitWidth: Math.max(Theme.ui(compact ? 48 : 60), Math.ceil(labelMetrics.advanceWidth)
                            + root.horizontalTextPadding)
    implicitHeight: compact ? Theme.compactButtonHeight : Theme.controlHeight
    width: implicitWidth
    height: implicitHeight
    padding: 0
    checkable: true
    hoverEnabled: true
    // Tab reaches the toggle without a click stealing focus from the map or editors.
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1.0 : 0.5

    Keys.onReturnPressed: animateClick()
    Keys.onEnterPressed: animateClick()

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: root.visualHeight
            radius: Theme.radiusMedium
            color: root.backgroundColor
            border.width: root.visualFocus ? Theme.focusBorderWidth : 0
            border.color: Theme.accent
        }
    }

    contentItem: Item {
        Text {
            id: labelText
            anchors.centerIn: parent
            width: Math.max(0, root.width - root.horizontalTextPadding)
            text: root.text
            color: root.labelColor
            font.pixelSize: root.compact ? Theme.fontSmall : Theme.fontMedium
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }
    }

    TextMetrics {
        id: labelMetrics
        font.pixelSize: root.compact ? Theme.fontSmall : Theme.fontMedium
        text: root.text
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
}
