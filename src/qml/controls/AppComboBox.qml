pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls

ComboBox {
    id: root

    readonly property real arrowSpace: Theme.ui(14) + Theme.gapMedium
    implicitWidth: Theme.ui(168)
    implicitHeight: Theme.controlHeight
    font.pixelSize: Theme.fontMedium
    contentItem: Text {
        leftPadding: Theme.gapMedium + Theme.gapTiny
        rightPadding: root.arrowSpace + Theme.gapSmall
        text: root.displayText
        font: root.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: AppIcon {
        x: root.width - width - Theme.gapMedium
        y: (root.height - height) / 2
        width: Theme.ui(14)
        height: width
        name: "caret_down"
        iconSize: width
        iconColor: Theme.muted
        opacity: root.enabled ? 0.85 : 0.45
    }
    background: Rectangle {
        radius: Theme.radiusMedium
        color: Theme.surfaceAlt
        border.width: root.activeFocus || root.popup.visible ? Theme.focusBorderWidth : 0
        border.color: Theme.accent
        opacity: root.enabled ? 1.0 : 0.5
    }
    delegate: ItemDelegate {
        id: option
        required property int index
        required property var modelData
        width: root.width - root.popup.leftPadding - root.popup.rightPadding
        implicitHeight: Theme.controlHeight
        highlighted: root.highlightedIndex === index
        text: root.textRole ? modelData[root.textRole] : modelData
        contentItem: Text {
            leftPadding: Theme.gapMedium
            rightPadding: Theme.gapMedium
            text: option.text
            color: option.highlighted ? Theme.accent : Theme.text
            font.pixelSize: Theme.fontMedium
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: option.highlighted ? Theme.accentSoft : "transparent"
        }
    }
    popup: Popup {
        y: root.height + Theme.gapSmall
        width: root.width
        implicitHeight: Math.min(contentItem.implicitHeight + padding * 2, Theme.ui(260))
        padding: Theme.gapSmall
        background: Rectangle {
            radius: Theme.radiusMedium
            color: Theme.surface
            border.width: Theme.hairline
            border.color: Theme.border
        }
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
