pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick
import QtQuick.Effects
import "controls"

AppCard {
    id: card
    interactive: true
    activeFocusOnTab: true
    hovered: cardMenu.visible || (!Theme.touch && (cardHover.hovered || actionsButton.hovered))
    border.width: activeFocus ? Theme.focusBorderWidth : (selected ? Math.max(1, Theme.borderWidth) : Theme.borderWidth)
    border.color: activeFocus ? Theme.accent : (selected ? Theme.accent : Theme.border)
    signal openRequested(string path, string title)
    signal deleteRequested(string path, string title)
    signal exportRequested(string path, string title)
    signal exportFolderRequested(string path, string title)
    signal exportAndOpenRequested(string path, string title)
    signal dataManagerRequested(string path, string title)
    property string title
    property string versionText
    property string tag
    property string sizeText
    property string sourceText
    property string pathText
    property url thumbnailSource
    property bool xorMarked
    property bool gridMode: false
    property bool appInternal: false
    Accessible.role: Accessible.Button
    Accessible.name: title
    Accessible.description: qsTr("%1, %2, %3").arg(versionText || qsTr("Unknown version")).arg(sizeText || "0 B").arg(sourceText
                                                                                                                      ? qsTranslate(
                                                                                                                            "WorldSource",
                                                                                                                            sourceText) :
                                                                                                                        qsTr("Bedrock"))
    Accessible.onPressAction: openRequested(pathText, title)

    Keys.onReturnPressed: openRequested(pathText, title)
    Keys.onEnterPressed: openRequested(pathText, title)

    component WorldThumbnail: Rectangle {
        color: Theme.surfaceAlt
        radius: Theme.radiusMedium
        clip: true
        AppIcon {
            anchors.centerIn: parent
            width: 28
            height: 28
            name: "broken_image"
            iconSize: width
            iconColor: Theme.accent
            opacity: 0.75
        }
        Image {
            id: thumbnailImage
            anchors.fill: parent
            source: card.thumbnailSource
            visible: false
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            smooth: true
            layer.enabled: true
        }
        Rectangle {
            id: thumbnailMask
            anchors.fill: parent
            visible: false
            radius: parent.radius
            color: "white"
            layer.enabled: true
            antialiasing: false
        }
        MultiEffect {
            anchors.fill: parent
            source: thumbnailImage
            visible: thumbnailImage.status === Image.Ready
            maskEnabled: true
            maskSource: thumbnailMask
            autoPaddingEnabled: false
        }
    }

    component WorldDetails: Column {
        id: details
        property string title
        property string versionText
        property string tag
        property string sizeText
        property string sourceText
        property string pathText
        property bool xorMarked
        property bool compact
        property bool showPath

        readonly property string versionLabel: versionText || qsTr("Unknown version")
        readonly property string timeLabel: tag || qsTr("Unknown time")
        readonly property string sizeLabel: sizeText || "0 B"
        readonly property string sourceLabel: sourceText ? qsTranslate("WorldSource", sourceText) : qsTr("Bedrock")
        readonly property int titleSize: compact ? Theme.fontMedium : Theme.fontLarge
        readonly property int secondarySize: Theme.fontSmall

        spacing: Theme.gapTiny

        Row {
            width: parent.width
            spacing: Theme.gapSmall
            Text {
                readonly property real badgeSpace: details.xorMarked ? badge.implicitWidth + parent.spacing : 0
                text: details.title
                color: Theme.text
                font.pixelSize: details.titleSize
                elide: Text.ElideRight
                width: Math.min(implicitWidth, Math.max(0, parent.width - badgeSpace))
            }
            Text {
                id: badge
                visible: details.xorMarked
                text: "[XOR]"
                color: Theme.danger
                font.pixelSize: details.secondarySize
            }
        }

        Item {
            width: parent.width
            height: Math.max(versionAndTime.height, sizeLabelText.height)

            Row {
                id: versionAndTime
                width: Math.max(0, parent.width - sizeLabelText.width - Theme.gapSmall)
                spacing: Theme.gapSmall
                Text {
                    id: versionLabelText
                    text: details.versionLabel
                    color: Theme.accent
                    font.pixelSize: details.secondarySize
                    width: Math.min(implicitWidth, Math.max(0, parent.width * (details.compact ? 0.5 : 0.55)))
                    elide: Text.ElideRight
                }
                Text {
                    id: metadataSeparator
                    text: "•"
                    color: Theme.muted
                    font.pixelSize: details.secondarySize
                }
                Text {
                    width: Math.max(0, parent.width - versionLabelText.width - parent.spacing * 2
                                    - metadataSeparator.width)

                    text: details.timeLabel
                    color: Theme.muted
                    font.pixelSize: details.secondarySize
                    elide: Text.ElideRight
                }
            }

            Text {
                id: sizeLabelText
                anchors.right: parent.right
                text: details.sizeLabel
                color: Theme.muted
                font.pixelSize: details.secondarySize
            }
        }

        Text {
            width: parent.width
            text: details.showPath && details.pathText.length > 0 ? details.sourceLabel + "  ·  " + details.pathText :
                                                                    details.sourceLabel
            color: Theme.muted
            font.pixelSize: details.secondarySize
            elide: details.compact ? Text.ElideRight : Text.ElideMiddle
        }
    }

    Row {
        visible: !card.gridMode
        anchors.fill: parent
        anchors.margins: Theme.gapMedium
        spacing: Theme.gapMedium

        WorldThumbnail {
            id: listThumbnail
            width: height
            height: parent.height
        }

        WorldDetails {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, parent.width - listThumbnail.width - actionsButton.width - Theme.gapMedium * 2)
            title: card.title
            versionText: card.versionText
            tag: card.tag
            sizeText: card.sizeText
            sourceText: card.sourceText
            pathText: card.pathText
            xorMarked: card.xorMarked
            compact: false
            showPath: true
        }
    }

    Column {
        id: gridContent
        visible: card.gridMode
        anchors.fill: parent
        anchors.margins: Theme.gapMedium
        spacing: Theme.gapSmall

        WorldThumbnail {
            width: parent.width
            height: Math.round(width / Theme.worldCardCoverAspectRatio)
        }

        WorldDetails {
            id: gridDetails
            width: Math.max(0, parent.width - actionsButton.width - Theme.gapSmall)
            title: card.title
            versionText: card.versionText
            tag: card.tag
            sizeText: card.sizeText
            sourceText: card.sourceText
            pathText: card.pathText
            xorMarked: card.xorMarked
            compact: true
            showPath: false
        }
    }

    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: card.openRequested(card.pathText, card.title)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        acceptedDevices: PointerDevice.Mouse
        onTapped: cardMenu.popup()
    }

    HoverHandler {
        id: cardHover
        enabled: !Theme.touch
        cursorShape: Qt.PointingHandCursor
    }

    AppIconButton {
        id: actionsButton
        hoverEnabled: !Theme.touch
        anchors.right: parent.right
        anchors.rightMargin: Theme.gapLarge
        y: card.gridMode ? gridContent.y + gridDetails.y + (gridDetails.height - height) / 2 : (card.height - height)
                           / 2
        z: 1
        iconName: "menu"
        label: qsTr("World actions")
        buttonSize: Theme.iconButtonSmallSize
        selected: cardMenu.visible
        onClicked: cardMenu.popup(actionsButton, actionsButton.width - cardMenu.width, actionsButton.height)
    }

    AppMenu {
        id: cardMenu
        AppMenuItem {
            text: qsTr("Data management")
            enabled: card.pathText.length > 0
            onTriggered: card.dataManagerRequested(card.pathText, card.title)
        }
        AppMenuItem {
            visible: !Theme.touch && Qt.platform.os !== "wasm"
            text: qsTr("Open containing folder")
            onTriggered: if (card.pathText.length > 0)
            App.revealPath(card.pathText)
        }
        AppMenuItem {
            enabled: !App.exportingWorld && !App.importingWorld && !App.deletingWorld
            text: qsTr("Export as mcworld")
            onTriggered: card.exportRequested(card.pathText, card.title)
        }
        AppMenuItem {
            visible: Qt.platform.os !== "wasm"
            enabled: !App.exportingWorld && !App.importingWorld && !App.deletingWorld
            text: qsTr("Export to folder")
            onTriggered: card.exportFolderRequested(card.pathText, card.title)
        }
        AppMenuItem {
            visible: Qt.platform.os === "android"
            enabled: !App.exportingWorld && !App.importingWorld && !App.deletingWorld
            text: qsTr("Export and open")
            onTriggered: card.exportAndOpenRequested(card.pathText, card.title)
        }
        AppMenuItem {
            visible: card.appInternal
            enabled: !App.deletingWorld && !App.importingWorld && !App.exportingWorld
            danger: true
            text: qsTr("Delete world")
            onTriggered: card.deleteRequested(card.pathText, card.title)
        }
    }
}
