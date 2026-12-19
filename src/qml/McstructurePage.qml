pragma ComponentBehavior: Bound

import BedrockMap 1.0
import QtQuick

Item {
    id: page
    property var session: null
    readonly property var controller: session ? session.controller : null
    objectName: "mcstructurePage"

    Rectangle {
        anchors.fill: parent
        color: Theme.surface
    }

    VoxelPreview {
        sessionSettings: page.session ? page.session.runtimeSettings : App.runtimeSettings
        anchors.fill: parent
        objectName: "mcstructurePreview"
        controller: page.controller
    }
}
