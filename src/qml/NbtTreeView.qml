pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import "controls"

Item {
    id: root
    property var model
    property int selectedRow: -1
    signal editRequested(int row)
    signal contextRequested(int row, real x, real y)

    function selectRow(row) {
        if (row < 0 || !model || row >= model.rowCount())
            return
        selectedRow = row
    }

    Connections {
        target: root.model
        function onRowLocated(row) {
            root.selectRow(row)
            list.positionViewAtIndex(row, ListView.Center)
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: root.model
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AppScrollBar {
            id: treeBar
        }

        delegate: Rectangle {
            id: row
            required property int index
            required property string key
            required property int tagType
            required property string typeName
            required property string value
            required property int depth
            required property bool hasChildren
            required property bool expanded

            width: Math.max(0, list.width - (treeBar.visible ? treeBar.width : 0))
            height: Theme.treeRowHeight
            radius: Theme.radiusSmall
            color: index === root.selectedRow ? Theme.accentSoft : "transparent"
            border.width: 0

            readonly property real indentStep: Theme.compact ? Theme.ui(12) : Theme.ui(15)
            readonly property real arrowX: Theme.gapSmall + row.depth * row.indentStep
            readonly property real iconX: row.arrowX + Theme.ui(16)
            readonly property real keyX: row.iconX + Theme.iconSmallSize + Theme.gapSmall
            readonly property bool hasValue: row.value.length > 0
            readonly property real availableTextWidth: Math.max(0, row.width - row.keyX - Theme.gapMedium)
            readonly property real maxKeyShare: row.hasValue ? Math.max(Theme.ui(64), availableTextWidth * 0.48) :
                                                               availableTextWidth

            readonly property real keyWidth: Math.min(Math.ceil(keyLabel.implicitWidth), row.maxKeyShare)
            readonly property real valueX: row.keyX + row.keyWidth + (row.key.length > 0 ? Theme.gapSmall
                                                                                           + Theme.gapTiny : 0)

            function requestContext(sceneX, sceneY) {
                root.selectRow(row.index)
                root.contextRequested(row.index, sceneX, sceneY)
            }

            Text {
                x: row.arrowX
                y: (row.height - height) / 2
                width: Theme.ui(16)
                visible: row.hasChildren
                text: row.expanded ? "▾" : "▸"
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            MouseArea {
                id: arrowMouse
                x: row.arrowX - Theme.gapTiny
                y: 0
                width: Theme.ui(20)
                height: row.height
                enabled: row.hasChildren
                z: 3
                onClicked: if (root.model)
                root.model.toggleExpanded(row.index)
                onPressAndHold: function (mouse) {
                    const point = row.mapToItem(null, mouse.x + arrowMouse.x, mouse.y)
                    row.requestContext(point.x, point.y)
                }
            }
            NbtTagTypeIcon {
                x: row.iconX
                y: (row.height - height) / 2
                tagType: row.tagType
            }
            Text {
                id: keyLabel
                x: row.keyX
                y: (row.height - height) / 2
                width: row.keyWidth
                text: row.key
                color: Theme.text
                font.family: "JetBrains Mono"
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
                maximumLineCount: 1
                verticalAlignment: Text.AlignVCenter
            }
            Text {
                x: row.valueX
                y: (row.height - height) / 2
                width: Math.max(0, row.width - row.valueX - Theme.gapMedium)
                text: row.value
                color: Theme.muted
                font.family: "JetBrains Mono"
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
                maximumLineCount: 1
                verticalAlignment: Text.AlignVCenter
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: function (mouse) {
                    root.selectRow(row.index)
                    if (mouse.button === Qt.RightButton) {
                        const scene = row.mapToItem(null, mouse.x, mouse.y)
                        root.contextRequested(row.index, scene.x, scene.y)
                    }
                }
                onDoubleClicked: {
                    root.selectRow(row.index)
                    if (row.hasChildren)
                    root.model.toggleExpanded(row.index)
                    else
                    root.editRequested(row.index)
                }
                onPressAndHold: function (mouse) {
                    const point = rowMouse.mapToItem(null, mouse.x, mouse.y)
                    row.requestContext(point.x, point.y)
                }
            }
        }
    }
}
