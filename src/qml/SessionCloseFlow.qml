import BedrockMap 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import "controls"

// Centralizes confirmed saves, the unsaved-changes prompt for closing a session,
// and the window close sequence that prompts for every dirty session in turn.
Item {
    id: root
    property var pendingSaveSession: null
    property var closingSession: null
    property var saveAsSession: null
    property bool closeSaveInProgress: false
    property bool closingWindow: false
    signal windowCloseReady

    function hasChunkChanges(session) {
        return !!session && session.kind === "world" && session.chunkEditor.dirty
    }

    function saveQuestion(session, closing) {
        if (hasChunkChanges(session))
            return qsTr("The current chunk has unapplied changes. Apply them and save the world?")
        if (session && session.kind === "world")
            return qsTr("This world has unsaved changes. Save the world?")
        return closing ? qsTr("Save changes before closing this session?") : qsTr("Save the pending in-memory changes?")
    }

    function saveLabel(session) {
        return hasChunkChanges(session) ? qsTr("Apply and save") : qsTr("Save")
    }

    function save(session) {
        if (!session || !session.titleBarSaveEnabled || closingSession || pendingSaveSession || saveConfirmation.opened
                || saveAsSession)
            return
        if (!session.dirty) {
            App.notifications.info(qsTr("There are no changes to save."))
            return
        }
        pendingSaveSession = session
        saveConfirmation.open()
    }

    function confirmPendingSave() {
        const session = pendingSaveSession
        pendingSaveSession = null
        saveConfirmation.close()
        if (session)
            beginSave(session)
    }

    function beginSave(session, destination) {
        const result = destination === undefined ? session.requestSave() : session.requestSave(destination)
        if (result === WorkspaceSession.RequiresSaveAs) {
            saveAsSession = session
            saveAsDialog.selectedFile = FileDialogSupport.selectedUrl(saveAsDialog, session.suggestedSaveFileName())
            saveAsDialog.open()
            return
        }
        if (session !== closingSession)
            return
        if (result === WorkspaceSession.Started)
            closeSaveInProgress = true
        else if (result === WorkspaceSession.Completed && !session.dirty)
            completeSessionClose()
        else
            abortClose()
    }

    function requestWindowClose() {
        if (closingWindow || closingSession || saveAsSession || saveConfirmation.opened || pendingSaveSession)
            return false
        if (App.firstDirtySessionIndex() < 0)
            return true
        closingWindow = true
        promptNextDirtySession()
        return false
    }

    function promptNextDirtySession() {
        if (closingSession)
            return
        if (!App.requestCloseFirstDirtySession()) {
            closingWindow = false
            Qt.callLater(root.windowCloseReady)
            return
        }
        // A dirty session prompts synchronously. If it became clean before the
        // request was handled it is removed without a prompt, so re-check after
        // the model update instead of stopping the close sequence.
        if (!closingSession)
            Qt.callLater(promptNextDirtySession)
    }

    function completeSessionClose() {
        const session = closingSession
        if (!session)
            return
        closeSaveInProgress = false
        closingSession = null
        App.discardSessionObject(session)
        // onClosed() continues the window close sequence after the prompt has
        // fully closed, so the next prompt cannot race the current one.
        closePrompt.close()
    }

    function abortClose() {
        closeSaveInProgress = false
        closingSession = null
        closingWindow = false
        closePrompt.close()
    }

    Connections {
        target: App
        function onSessionCloseRequested(session) {
            if (root.closingSession || root.pendingSaveSession || root.saveAsSession)
                return
            root.closingSession = session
            root.closeSaveInProgress = session.saving
            closePrompt.open()
        }
    }
    Connections {
        target: root.closeSaveInProgress ? root.closingSession : null
        function onSaved() {
            if (root.closingSession && !root.closingSession.dirty)
                root.completeSessionClose()
            else
                root.abortClose()
        }
        function onSaveFailed(message) {
            root.abortClose()
        }
    }

    FileUrlDialog {
        id: saveAsDialog
        title: qsTr("Save NBT file")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "nbt"
        nameFilters: FileDialogSupport.nbtFilters
        onAccepted: {
            const session = root.saveAsSession
            root.saveAsSession = null
            if (session)
                root.beginSave(session, selectedUrl)
        }
        onRejected: {
            const session = root.saveAsSession
            root.saveAsSession = null
            if (session && session === root.closingSession)
                root.abortClose()
        }
    }

    AppDialog {
        id: saveConfirmation
        title: qsTr("Confirm save")
        onClosed: root.pendingSaveSession = null
        contentItem: Column {
            spacing: Theme.gapMedium
            Text {
                width: parent.width
                visible: !!root.pendingSaveSession
                text: root.pendingSaveSession ? (root.pendingSaveSession.title || SessionKindRegistry.untitledTitle(
                                                     root.pendingSaveSession.kind)) : ""
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                text: root.saveQuestion(root.pendingSaveSession, false)
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                wrapMode: Text.WordWrap
            }
            Row {
                anchors.right: parent.right
                spacing: Theme.gapMedium
                AppButton {
                    text: qsTr("Cancel")
                    onClicked: saveConfirmation.close()
                }
                AppButton {
                    text: root.saveLabel(root.pendingSaveSession)
                    primary: true
                    enabled: !!root.pendingSaveSession && root.pendingSaveSession.titleBarSaveEnabled
                    onClicked: root.confirmPendingSave()
                }
            }
        }
    }

    AppDialog {
        id: closePrompt
        title: qsTr("Unsaved changes")
        onClosed: {
            // The session is still set when the prompt was dismissed instead of resolved.
            if (root.closingSession) {
                root.closeSaveInProgress = false
                root.closingSession = null
                root.closingWindow = false
                return
            }
            if (root.closingWindow)
                Qt.callLater(root.promptNextDirtySession)
        }
        contentItem: Column {
            spacing: Theme.gapMedium
            Text {
                width: parent.width
                visible: !!root.closingSession
                text: root.closingSession ? (root.closingSession.title || SessionKindRegistry.untitledTitle(
                                                 root.closingSession.kind)) : ""
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                text: root.saveQuestion(root.closingSession, true)
                color: Theme.text
                font.pixelSize: Theme.fontMedium
                wrapMode: Text.WordWrap
            }
            Flow {
                width: parent.width
                layoutDirection: Qt.RightToLeft
                spacing: Theme.gapMedium
                AppButton {
                    primary: true
                    text: root.closingSession && root.closingSession.saving ? qsTr("Saving…") : root.saveLabel(
                                                                                  root.closingSession)
                    enabled: !!root.closingSession && root.closingSession.titleBarSaveEnabled && !root.saveAsSession
                    onClicked: root.beginSave(root.closingSession)
                }
                AppButton {
                    enabled: !!root.closingSession && !root.closingSession.saving
                    danger: true
                    text: root.hasChunkChanges(root.closingSession) ? qsTr("Discard all changes") : qsTr("Discard")
                    onClicked: root.completeSessionClose()
                }
                AppButton {
                    text: qsTr("Cancel")
                    onClicked: root.abortClose()
                }
            }
        }
    }
}
