pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

AppDialog {
    id: root
    property int mode: 0
    property int sourceRow: -1
    property int tagType: 1
    property int lockedChildType: -1
    property bool typeLocked: false
    property string tagKey: ""
    property string tagValue: ""
    readonly property var typeIds: [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]
    readonly property var typeNames: [qsTr("Byte"), qsTr("Short"), qsTr("Int"), qsTr("Long"), qsTr("Float"), qsTr(
            "Double"), qsTr("Byte Array"), qsTr("String"), qsTr("List"), qsTr("Compound"), qsTr("Int Array"), qsTr(
            "Long Array")]
    signal commitRequested(int type, string key, string value)

    component TypeLabel: Item {
        id: labelItem
        property string label
        property int tagType: 0
        property real leftPadding: 0
        property real rightPadding: 0
        property alias font: labelText.font

        implicitWidth: leftPadding + rightPadding + labelText.implicitWidth + Theme.iconSmallSize + Theme.gapMedium
        implicitHeight: Math.max(Theme.iconSmallSize, labelText.implicitHeight)

        Row {
            anchors.fill: parent
            anchors.leftMargin: labelItem.leftPadding
            anchors.rightMargin: labelItem.rightPadding
            spacing: Theme.gapMedium

            NbtTagTypeIcon {
                anchors.verticalCenter: parent.verticalCenter
                tagType: labelItem.tagType
            }
            Text {
                id: labelText
                width: Math.max(0, parent.width - x)
                anchors.verticalCenter: parent.verticalCenter
                text: labelItem.label
                color: Theme.text
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
    }

    focus: true
    preferredWidth: Theme.ui(440)
    title: mode === 0 ? qsTr("Add NBT tag") : qsTr("Edit NBT tag")

    function openCreate(row, childType) {
        mode = 0
        sourceRow = row
        lockedChildType = childType
        typeLocked = childType >= 0
        tagType = childType >= 0 ? childType : 1
        tagKey = ""
        tagValue = ""
        open()
        keyField.forceActiveFocus()
    }
    function openModify(row, info) {
        mode = 1
        sourceRow = row
        lockedChildType = -1
        typeLocked = true
        tagType = info.type
        tagKey = info.key
        tagValue = String(info.value)
        open()
        keyField.forceActiveFocus()
    }
    function typeIndexForId(id) {
        for (let i = 0; i < typeIds.length; ++i)
            if (typeIds[i] === id)
                return i
        return 0
    }

    contentItem: ColumnLayout {
        spacing: Theme.gapSmall
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Key")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
                Layout.preferredWidth: 54
            }
            AppTextField {
                id: keyField
                Layout.fillWidth: true
                text: root.tagKey
                onTextEdited: root.tagKey = text
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !root.typeLocked
            Text {
                text: qsTr("Type")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
                Layout.preferredWidth: 54
            }
            AppComboBox {
                id: typeCombo
                Layout.fillWidth: true
                model: root.typeNames
                currentIndex: root.typeIndexForId(root.tagType)
                enabled: !root.typeLocked
                onActivated: root.tagType = root.typeIds[currentIndex]
                contentItem: TypeLabel {
                    leftPadding: Theme.gapLarge
                    rightPadding: Theme.iconSmallSize + Theme.gapMedium
                    label: typeCombo.displayText
                    tagType: root.typeIds[typeCombo.currentIndex]
                    font: typeCombo.font
                }
                delegate: ItemDelegate {
                    id: typeOption
                    required property int index
                    required property var modelData
                    width: typeCombo.width
                    implicitHeight: Theme.controlHeight
                    highlighted: typeCombo.highlightedIndex === index
                    text: modelData
                    contentItem: TypeLabel {
                        leftPadding: Theme.gapLarge
                        rightPadding: Theme.gapLarge
                        label: typeOption.text
                        tagType: root.typeIds[typeOption.index]
                        font.pixelSize: Theme.fontMedium
                    }
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: typeOption.highlighted ? Theme.surfaceAlt : "transparent"
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: root.tagType !== 9 && root.tagType !== 10
            Text {
                Layout.preferredWidth: 54
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: Theme.gapTiny
                text: qsTr("Value")
                color: Theme.muted
                font.pixelSize: Theme.fontMedium
            }
            Flickable {
                id: valueScroll
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(64, Math.round(Theme.fontMedium * 3.6))
                contentWidth: width
                contentHeight: valueField.height
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                ScrollBar.vertical: AppScrollBar {}
                AppTextArea {
                    id: valueField
                    width: valueScroll.width
                    height: Math.max(valueScroll.height, implicitHeight)
                    text: root.tagValue
                    enabled: root.tagType !== 9 && root.tagType !== 10
                    font.family: "JetBrains Mono"
                    placeholderText: root.tagType === 9 || root.tagType === 10 ? qsTr(
                                                                                     "Container children are edited in the tree") :
                                                                                 qsTr("Enter a value; arrays accept spaces or commas")
                    onTextChanged: root.tagValue = text
                    onCursorRectangleChanged: {
                        if (!activeFocus || valueScroll.moving)
                        return
                        const top = cursorRectangle.y
                        const bottom = top + cursorRectangle.height
                        if (top < valueScroll.contentY)
                        valueScroll.contentY = Math.max(0, top - topPadding)
                        else if (bottom > valueScroll.contentY + valueScroll.height)
                        valueScroll.contentY = Math.max(0, bottom + bottomPadding - valueScroll.height)
                    }
                }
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
                primary: true
                text: root.mode === 0 ? qsTr("Add") : qsTr("Apply")
                onClicked: {
                    root.tagKey = keyField.text
                    root.tagValue = valueField.text
                    root.commitRequested(root.tagType, root.tagKey, root.tagValue)
                }
            }
        }
    }
}
