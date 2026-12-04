pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick

Rectangle {
    id: root
    property var options: []
    property int currentIndex: 0
    property bool fitLabels: false
    readonly property int optionCount: options.length
    readonly property real availableTrackWidth: Math.max(0, width - Theme.gapTiny * 2)
    readonly property real totalSpacing: Theme.gapTiny * Math.max(0, optionCount - 1)
    readonly property real naturalContentWidth: {
        let sum = 0
        for (let i = 0; i < optionButtons.count; ++i) {
            const item = optionButtons.itemAt(i)
            if (item)
            sum += item.implicitWidth
        }
        return sum + totalSpacing
    }
    readonly property real extraPerOption: (!fitLabels && optionCount > 0 && availableTrackWidth > naturalContentWidth) ? (
                                                                                                                              availableTrackWidth
                                                                                                                              - naturalContentWidth)
                                                                                                                          / optionCount :
                                                                                                                          0
    signal activated(int index)

    function ensureCurrentVisible() {
        if (tabFlick.contentWidth <= tabFlick.width)
            return
        const button = optionButtons.itemAt(currentIndex)
        if (!button)
            return
        const targetX = button.x < tabFlick.contentX ? button.x : Math.max(tabFlick.contentX, button.x + button.width
                                                                           - tabFlick.width)
        tabFlick.contentX = Math.max(0, Math.min(targetX, tabFlick.contentWidth - tabFlick.width))
    }
    onCurrentIndexChanged: Qt.callLater(ensureCurrentVisible)
    onOptionsChanged: Qt.callLater(ensureCurrentVisible)
    onWidthChanged: Qt.callLater(ensureCurrentVisible)

    implicitHeight: Theme.segmentedHeight
    implicitWidth: fitLabels ? naturalContentWidth + Theme.gapTiny * 2 : 0
    radius: Theme.radiusLarge
    color: Theme.surfaceAlt
    border.width: 0
    clip: true

    Flickable {
        id: tabFlick
        anchors.fill: parent
        anchors.margins: Theme.gapTiny
        contentWidth: row.width
        contentHeight: height
        clip: true
        interactive: contentWidth > width
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds

        DragHandler {
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            property real startContentX: 0

            onActiveChanged: {
                if (active)
                startContentX = tabFlick.contentX
            }
            onTranslationChanged: {
                if (!active)
                return
                const maxX = Math.max(0, tabFlick.contentWidth - tabFlick.width)
                tabFlick.contentX = Math.max(0, Math.min(maxX, startContentX - translation.x))
            }
        }

        Row {
            id: row
            height: parent.height
            spacing: Theme.gapTiny
            Repeater {
                id: optionButtons
                model: root.options
                delegate: AppButton {
                    required property string modelData
                    required property int index
                    text: modelData
                    compact: true
                    flat: true
                    showBorder: false
                    active: root.currentIndex === index
                    width: root.fitLabels ? implicitWidth : implicitWidth + root.extraPerOption
                    height: row.height
                    cornerRadius: Math.max(Theme.radiusSmall, root.radius - Theme.gapTiny)
                    visualHeight: height
                    onClicked: root.activated(index)
                }
            }
        }
    }
}
