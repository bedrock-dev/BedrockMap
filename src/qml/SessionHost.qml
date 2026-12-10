pragma ComponentBehavior: Bound
import BedrockMap 1.0

import QtQuick

/// Retains each kind of workspace page while switching between sessions.
Item {
    id: host
    property var activeSession
    property int currentIndex: 0
    property var worldSession: null
    property var nbtSession: null
    property var structureSession: null
    property var dataManagerSession: null
    readonly property bool structureActive: !!activeSession && activeSession.kind === "mcstructure"
    property bool structureLoaded: false
    property bool worldLoaded: false
    property bool nbtLoaded: false
    property bool dataManagerLoaded: false
    readonly property bool nbtActive: !!activeSession && activeSession.kind === "nbt"
    readonly property bool dataManagerActive: !!activeSession && activeSession.kind === "dataManager"
    readonly property bool dataManagerVisible: !!dataManagerSession && dataManagerActive
    readonly property bool worldVisible: !!worldSession && !!activeSession && activeSession.kind === "world"
    readonly property bool nbtVisible: !!nbtSession && nbtActive
    /// The visible world's workspace, which owns its child-page stack.
    readonly property var worldWorkspace: worldVisible && worldLoader.item ? worldLoader.item.worldWorkspace : null
    signal closeRequested(int index)
    signal saveRequested

    Connections {
        target: App
        function onSessionAboutToClose(session) {
            if (host.worldSession === session) {
                host.worldLoaded = false
                host.worldSession = null
            }
            if (host.nbtSession === session) {
                host.nbtLoaded = false
                host.nbtSession = null
            }
            if (host.structureSession === session) {
                host.structureLoaded = false
                host.structureSession = null
            }
            if (host.dataManagerSession === session) {
                host.dataManagerLoaded = false
                host.dataManagerSession = null
            }
        }
    }

    function syncSession() {
        if (!activeSession || !SessionKindRegistry.definition(activeSession.kind))
            return
        if (activeSession.kind === "nbt")
            nbtSession = activeSession
        else if (activeSession.kind === "dataManager")
            dataManagerSession = activeSession
        else if (activeSession.kind === "mcstructure")
            structureSession = activeSession
        else if (activeSession.kind === "world")
            worldSession = activeSession
    }

    onActiveSessionChanged: syncSession()
    Component.onCompleted: syncSession()

    Loader {
        id: worldLoader
        anchors.fill: parent
        active: !!host.worldSession && (host.worldVisible || host.worldLoaded)
        visible: host.worldVisible
        sourceComponent: worldComponent
        onLoaded: host.worldLoaded = true
    }

    Loader {
        id: nbtLoader
        anchors.fill: parent
        active: !!host.nbtSession && (host.nbtActive || host.nbtLoaded)
        visible: host.nbtVisible
        sourceComponent: nbtComponent
        onLoaded: host.nbtLoaded = true
    }

    Loader {
        anchors.fill: parent
        active: !!host.structureSession && (host.structureActive || host.structureLoaded)
        visible: host.structureActive
        sourceComponent: structureComponent
        onLoaded: host.structureLoaded = true
    }

    Loader {
        anchors.fill: parent
        active: !!host.dataManagerSession && (host.dataManagerActive || host.dataManagerLoaded)
        visible: host.dataManagerVisible
        sourceComponent: dataManagerComponent
        onLoaded: host.dataManagerLoaded = true
    }

    Component {
        id: structureComponent
        McstructurePage {
            session: host.structureSession
        }
    }

    Component {
        id: worldComponent
        OpenWorldPage {
            currentIndex: host.currentIndex
            activeSession: host.worldSession
            onCloseRequested: index => host.closeRequested(index)
            onSaveRequested: host.saveRequested()
        }
    }

    Component {
        id: nbtComponent
        NbtEditorPage {
            document: host.nbtSession ? host.nbtSession.document : null
            onCloseRequested: host.closeRequested(host.currentIndex)
            onSaveRequested: host.saveRequested()
        }
    }

    Component {
        id: dataManagerComponent
        DataManagerPage {
            session: host.dataManagerSession
        }
    }
}
