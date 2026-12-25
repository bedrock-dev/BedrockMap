pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

AppDialog {
    id: panel
    required property var controller
    signal exportRequested(int area, int pixelsPerChunk, bool transparent)
    readonly property int scope: area.currentIndex === 0 ? 0 : area.currentIndex === area.count - 1 ? 2 : 1
    readonly property int pixelsPerChunk: 512 >> Math.max(0, resolution.currentIndex)
    readonly property size pixels: visible && controller ? controller.screenshotSize(scope, pixelsPerChunk) : Qt.size(0,
                                                                                                                      0)
    readonly property int chunks: controller && controller.selectionRectCount === 1 ? controller.selectionChunkCount : 0
    preferredWidth: Theme.ui(480)
    readonly property real fieldWidth: Math.min(Theme.ui(232), settings.width * 0.62)
    onAboutToShow: {
        area.currentIndex = chunks > 0 ? 1 : 0
        scroll.contentY = 0
    }

    component Caption: Text {
        Layout.fillWidth: true
        font.pixelSize: Theme.fontMedium
        color: Theme.text
        wrapMode: Text.WordWrap
    }

    contentItem: ColumnLayout {
        spacing: Theme.gapLarge

        Flickable {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: settings.implicitHeight
            contentHeight: settings.implicitHeight
            contentWidth: width
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}

            ColumnLayout {
                id: settings
                width: scroll.width - Theme.gapMedium
                spacing: Theme.gapLarge

                RowLayout {
                    Layout.fillWidth: true
                    Caption {
                        text: qsTr("Area")
                    }
                    AppComboBox {
                        id: area
                        Layout.preferredWidth: panel.fieldWidth
                        model: panel.chunks > 0 ? [qsTr("Current view"), qsTr("Selection (%1 chunks)").arg(panel.chunks),
                                                   qsTr("Entire dimension")] : [qsTr("Current view"), qsTr(
                                                                                    "Entire dimension")]
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Caption {
                        text: qsTr("Pixels per block")
                    }
                    AppComboBox {
                        id: resolution
                        Layout.preferredWidth: panel.fieldWidth
                        model: ["32", "16", "8", "4", "2", "1", "1/2", "1/4", "1/8"]
                        currentIndex: 1
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: Theme.hairline
                    color: Theme.border
                }
                AppCheckBox {
                    id: transparent
                    Layout.fillWidth: true
                    checked: true
                    wrapText: true
                    text: qsTr("Transparent background for missing chunks")
                }

                Rectangle {
                    Layout.fillWidth: true
                    visible: hint.text.length > 0
                    implicitHeight: hint.implicitHeight + Theme.gapLarge * 2
                    radius: Theme.radiusMedium
                    color: Theme.surfaceAlt
                    Text {
                        id: hint
                        anchors.centerIn: parent
                        width: parent.width - Theme.gapLarge * 2
                        font.pixelSize: Theme.fontSmall
                        color: Theme.muted
                        wrapMode: Text.WordWrap
                        text: {
                            if (!panel.visible || !panel.controller)
                            return ""
                            if (panel.scope === 2 && panel.pixels.width < 0)
                            return qsTr(
                                "No indexed chunks in this dimension. Enable chunk indexing and reopen the world.")
                            if (panel.pixels.width === 0)
                            return qsTr("Image dimensions exceed the PNG limit. Reduce the area or resolution.")
                            if (panel.pixels.width > panel.controller.maxPngWidth)
                            return qsTr("Image too wide. Reduce the area or resolution.")
                            return ""
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapMedium
            Caption {
                visible: panel.pixels.width > 0
                text: qsTr("%1 × %2 px").arg(panel.pixels.width).arg(panel.pixels.height)
                color: Theme.muted
            }
            Item {
                Layout.fillWidth: true
                visible: panel.pixels.width <= 0
            }
            AppButton {
                text: qsTr("Cancel")
                onClicked: panel.reject()
            }
            AppButton {
                text: qsTr("Screenshot")
                primary: true
                enabled: panel.pixels.width > 0 && panel.pixels.width <= panel.controller.maxPngWidth
                         && panel.pixels.height > 0
                onClicked: {
                    panel.exportRequested(panel.scope, panel.pixelsPerChunk, transparent.checked)
                    panel.accept()
                }
            }
        }
    }
}
