pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

AppDialog {
    id: panel
    required property var controller
    required property bool oblique
    signal exportRequested(int area, int pixelsPerChunk, bool transparent)
    readonly property int scope: area.currentIndex === 0 ? 0 : area.currentIndex === area.count - 1 ? 2 : 1
    readonly property int pixelsPerChunk: 512 >> Math.max(0, resolution.currentIndex)
    readonly property size pixels: visible && controller ? controller.screenshotSize(scope, pixelsPerChunk) : Qt.size(0,
                                                                                                                      0)
    readonly property int chunks: controller ? controller.selectionChunkCount : 0
    readonly property var dimensions: [qsTr("Overworld"), qsTr("Nether"), qsTr("The End")]
    readonly property var layers: [qsTr("Terrain"), qsTr("Biomes"), qsTr("Cave")]
    readonly property string dimension: controller ? dimensions[controller.dimension] ?? qsTr("Dimension %1").arg(
                                                         controller.dimension) : ""
    readonly property string layerName: controller ? layers[controller.layer] ?? "" : ""
    title: qsTr("Map export")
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
                        text: qsTr("PNG image")
                        font.bold: true
                    }
                    Caption {
                        text: panel.dimension + "  ·  " + panel.layerName
                        color: Theme.muted
                        horizontalAlignment: Text.AlignRight
                    }
                }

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
                        text: qsTr("Resolution")
                    }
                    AppComboBox {
                        id: resolution
                        Layout.preferredWidth: panel.fieldWidth
                        model: [qsTr("%1 pixels / block").arg(32), qsTr("%1 pixels / block").arg(16), qsTr(
                                "%1 pixels / block").arg(8), qsTr("%1 pixels / block").arg(4), qsTr(
                                "%1 pixels / block").arg(2), qsTr("1 block / pixel"), qsTr("2 blocks / pixel"), qsTr(
                                "4 blocks / pixel"), qsTr("8 blocks / pixel")]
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
                            if (panel.pixels.width === 0)
                            return qsTr("Image dimensions exceed the PNG limit. Reduce the area or resolution.")
                            if (panel.scope === 2 && panel.pixels.width < 0)
                            return qsTr(
                                "No indexed chunks in this dimension. Enable chunk indexing and reopen the world.")
                            if (panel.controller && panel.pixels.width > panel.controller.maxPngWidth)
                            return qsTr("Image too wide. Reduce the area or resolution.")
                            if (panel.scope === 2)
                            return qsTr("Distant chunks can leave large gaps in a single image. Select a smaller area.")
                            if (panel.oblique)
                            return qsTr(
                                "Oblique terrain with the current layer and filters. Selected chunks include their full projected height.")
                            return qsTr("One PNG image using the current layer and map filters.")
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
                text: qsTr("Export")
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
