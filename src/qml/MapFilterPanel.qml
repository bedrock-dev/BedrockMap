import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "controls"

AppCard {
    id: root

    property var controller
    property bool browseOnly: false
    property bool blockBlackMode: true
    property bool biomeBlackMode: true
    property bool actorBlackMode: true
    property bool layerEnabled: false
    property int fixedLayer: 64
    readonly property bool caveLayer: !!controller && controller.layer === 2
    readonly property real naturalHeight: popupColumn.implicitHeight + Theme.gapLarge * 2
    signal closeRequested

    function formatList(values) {
        if (!values || values.length === undefined)
            return ""
        const parts = []
        for (let index = 0; index < values.length; ++index)
            parts.push(String(values[index]))
        return parts.join(", ")
    }

    function splitList(text) {
        const result = []
        const values = String(text).split(/[\s,;，；]+/)
        for (let index = 0; index < values.length; ++index) {
            const value = values[index].trim()
            if (value.length > 0 && result.indexOf(value) < 0)
                result.push(value)
        }
        return result
    }

    function splitBiomeIds(text) {
        const result = []
        const values = splitList(text)
        for (let index = 0; index < values.length; ++index) {
            const value = Number(values[index])
            if (Number.isInteger(value) && result.indexOf(value) < 0)
                result.push(value)
        }
        return result
    }

    property string presetName: ""
    readonly property bool editablePreset: FilterPresets.names.indexOf(presetName) > 0

    function populate(options, name = "") {
        presetName = name
        options = options || ({})
        blockBlackMode = options.blockBlackMode !== undefined ? Boolean(options.blockBlackMode) : true
        biomeBlackMode = options.biomeBlackMode !== undefined ? Boolean(options.biomeBlackMode) : true
        actorBlackMode = options.actorBlackMode !== undefined ? Boolean(options.actorBlackMode) : true
        layerEnabled = Boolean(options.layerEnabled)
        fixedLayer = options.layer !== undefined ? Number(options.layer) : 64
        blockFilter.text = formatList(options.blockList)
        biomeFilter.text = formatList(options.biomeList)
        actorFilter.text = formatList(options.actorList)
    }

    function refresh() {
        const options = controller ? controller.mapFilterOptions() : FilterPresets.rules("default")
        populate(options, FilterPresets.matchingName(options))
    }

    function resetDraft() {
        populate(FilterPresets.rules("default"), "default")
    }

    function draftRules() {
        return {
            blockBlackMode: blockBlackMode,
            blockList: splitList(blockFilter.text),
            biomeBlackMode: biomeBlackMode,
            biomeList: splitBiomeIds(biomeFilter.text),
            actorBlackMode: actorBlackMode,
            actorList: splitList(actorFilter.text),
            layerEnabled: layerEnabled,
            layer: fixedLayer
        }
    }

    function applyDraft() {
        if (controller && controller.applyMapFilterOptions(draftRules()))
            root.closeRequested()
    }

    AppDialog {
        id: saveDialog
        title: qsTr("Save filter preset as")
        readonly property string preset: nameField.text.trim()
        readonly property bool exists: FilterPresets.names.indexOf(preset) >= 0
        onOpened: {
            nameField.forceActiveFocus()
            nameField.selectAll()
        }
        contentItem: ColumnLayout {
            spacing: Theme.gapMedium
            AppTextField {
                id: nameField
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                placeholderText: qsTr("Preset name")
                maximumLength: 80
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: saveDialog.exists ? qsTr("This name is already in use.") : qsTr(
                                              "All filter settings, including fixed Y, are shared across worlds.")
                font.pixelSize: Theme.fontSmall
                color: saveDialog.exists ? Theme.danger : Theme.muted
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                AppButton {
                    text: qsTr("Cancel")
                    onClicked: saveDialog.close()
                }
                AppButton {
                    text: qsTr("Save as")
                    primary: true
                    enabled: saveDialog.preset.length > 0 && !saveDialog.exists
                    onClicked: {
                        const error = FilterPresets.createPreset(saveDialog.preset, root.draftRules())
                        if (error) {
                            App.notifications.error(error)
                            return
                        }
                        root.presetName = saveDialog.preset
                        saveDialog.close()
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: deleteDialog
        title: qsTr("Delete filter preset")
        message: qsTr("Delete preset %1 from all worlds?").arg(root.presetName)
        confirmText: qsTr("Delete")
        danger: true
        onConfirmed: {
            const error = FilterPresets.remove(root.presetName)
            if (error)
                App.notifications.error(error)
            else
                root.presetName = ""
        }
    }

    component FilterEditor: ColumnLayout {
        id: editor

        property string title
        property string placeholderText
        property bool blackMode
        property alias text: field.text
        signal modeChanged(bool blackMode)

        Layout.fillWidth: true
        spacing: Theme.gapSmall

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gapSmall

            Text {
                Layout.fillWidth: true
                text: editor.title
                color: Theme.text
                font.pixelSize: Theme.fontMedium
            }

            AppSegmentedControl {
                Layout.preferredWidth: 142
                Layout.preferredHeight: Theme.buttonHeight
                options: [qsTr("Exclude"), qsTr("Include")]
                currentIndex: editor.blackMode ? 0 : 1
                onActivated: index => editor.modeChanged(index === 0)
            }
        }

        AppTextArea {
            id: field
            Layout.fillWidth: true
            Layout.preferredHeight: 72
            placeholderText: editor.placeholderText
        }
    }

    onVisibleChanged: if (visible)
                          refresh()
    onControllerChanged: if (!controller && visible)
                             root.closeRequested()

    Flickable {
        id: contentFlick
        anchors.fill: parent
        contentWidth: width
        contentHeight: popupColumn.implicitHeight + Theme.gapLarge * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AppScrollBar {}

        ColumnLayout {
            id: popupColumn
            x: Theme.gapLarge
            y: Theme.gapLarge
            width: contentFlick.width - Theme.gapLarge * 2
            spacing: Theme.gapMedium

            AppComboBox {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                model: FilterPresets.names
                currentIndex: FilterPresets.names.indexOf(root.presetName)
                displayText: root.presetName || qsTr("Custom")
                onActivated: index => {
                    const name = textAt(index)
                    root.populate(FilterPresets.rules(name), name)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gapSmall
                AppButton {
                    Layout.fillWidth: true
                    text: qsTr("Save")
                    compact: true
                    enabled: root.editablePreset
                    onClicked: {
                        const error = FilterPresets.save(root.presetName, root.draftRules())
                        if (error)
                            App.notifications.error(error)
                    }
                }
                AppButton {
                    Layout.fillWidth: true
                    text: qsTr("Save as")
                    compact: true
                    enabled: !FilterPresets.loadError
                    onClicked: {
                        nameField.clear()
                        saveDialog.open()
                    }
                }
                AppButton {
                    Layout.fillWidth: true
                    text: qsTr("Delete")
                    compact: true
                    danger: true
                    enabled: root.editablePreset
                    onClicked: deleteDialog.open()
                }
            }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: FilterPresets.loadError
                color: Theme.danger
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.WrapAnywhere
            }

            FilterEditor {
                id: blockFilter
                title: qsTr("Blocks")
                placeholderText: qsTr("Separate IDs or patterns with spaces or commas, e.g. stone, *_ore")
                blackMode: root.blockBlackMode
                onModeChanged: blackMode => root.blockBlackMode = blackMode
            }

            FilterEditor {
                id: biomeFilter
                title: qsTr("Biomes")
                placeholderText: qsTr("Biome IDs, separated by spaces or commas")
                blackMode: root.biomeBlackMode
                onModeChanged: blackMode => root.biomeBlackMode = blackMode
            }

            FilterEditor {
                id: actorFilter
                visible: !root.browseOnly
                title: qsTr("Entities")
                placeholderText: qsTr("Separate IDs or patterns with spaces or commas, e.g. item, *zombie*")
                blackMode: root.actorBlackMode
                onModeChanged: blackMode => root.actorBlackMode = blackMode
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.hairline
                color: Theme.border
            }

            RowLayout {
                visible: !root.caveLayer
                Layout.fillWidth: true
                spacing: Theme.gapSmall

                AppToggle {
                    text: qsTr("Fixed Y layer")
                    checked: root.layerEnabled
                    onToggled: root.layerEnabled = checked
                }

                Item {
                    Layout.fillWidth: true
                }

                AppSpinBox {
                    Layout.preferredWidth: 112
                    from: -64
                    to: 319
                    value: root.fixedLayer
                    enabled: root.layerEnabled
                    onValueModified: root.fixedLayer = value
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gapSmall

                Item {
                    Layout.fillWidth: true
                }

                AppButton {
                    text: qsTr("Reset")
                    onClicked: root.resetDraft()
                }

                AppButton {
                    text: qsTr("Cancel")
                    onClicked: root.closeRequested()
                }

                AppButton {
                    text: qsTr("Apply")
                    primary: true
                    onClicked: root.applyDraft()
                }
            }
        }
    }
}
