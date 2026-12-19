import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root
    property string tooltip
    property bool primary: false
    property bool danger: false
    property bool active: false
    property bool compact: false
    property bool flat: false
    property bool showBorder: false
    property real visualHeight: height
    property real cornerRadius: Theme.radiusMedium

    readonly property bool hot: hovered || pressed
    readonly property real labelPadding: compact ? Theme.gapMedium + Theme.gapTiny : Theme.gapLarge
    readonly property color contentColor: {
        if (root.primary)
            return Theme.accentForeground
        if (root.danger)
            return Theme.danger
        if (root.active)
            return Theme.accent
        return Theme.text
    }
    readonly property color backgroundColor: {
        if (root.primary)
            return root.hot ? Qt.darker(Theme.accentFill, 1.08) : Theme.accentFill
        if (root.danger)
            return Theme.dangerSoft
        if (root.active)
            return Theme.accentSoft
        if (root.flat)
            return root.hot ? Theme.surfaceAlt : "transparent"
        return root.hot ? Qt.lighter(Theme.surfaceAlt, Theme.dark ? 1.15 : 0.96) : Theme.surfaceAlt
    }
    readonly property real visualBorderWidth: {
        if (root.visualFocus)
            return Theme.focusBorderWidth
        if (root.showBorder)
            return Theme.borderWidth
        return 0
    }
    readonly property color visualBorderColor: {
        if (root.visualFocus || root.primary)
            return Theme.accent
        if (root.danger)
            return Theme.danger
        return Theme.border
    }
    implicitWidth: Math.max(Theme.ui(compact ? 48 : 72), Math.ceil(label.implicitWidth) + labelPadding * 2)
    implicitHeight: compact ? Theme.compactButtonHeight : Theme.buttonHeight
    padding: 0
    hoverEnabled: true
    // Tab reaches the button without a click stealing focus from the map or editors.
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1.0 : 0.5

    Keys.onReturnPressed: animateClick()
    Keys.onEnterPressed: animateClick()

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: Math.max(0, Math.min(root.height, root.visualHeight))
            radius: root.cornerRadius
            color: root.backgroundColor
            border.width: root.visualBorderWidth
            border.color: root.visualBorderColor
        }
    }

    contentItem: Item {
        Item {
            anchors.centerIn: parent
            width: Math.max(0, Math.min(root.width - root.labelPadding * 2, label.implicitWidth))
            height: parent.height
            Text {
                id: label
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: root.text
                color: root.contentColor
                font.pixelSize: root.compact ? Theme.fontSmall : Theme.fontMedium
                elide: Text.ElideRight
            }
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    AppToolTip {
        text: root.tooltip
        shown: root.tooltip.length > 0 && root.hovered
    }
}
