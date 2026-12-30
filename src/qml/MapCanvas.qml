import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import BedrockMap 1.0
import "controls"

Item {
    id: canvas
    // Scene Graph children must stay inside the map viewport. Without this,
    // terrain geometry can paint over the sidebar because QQuickItem does not
    // clip descendants by default.
    clip: true
    property var controller
    property var sessionSettings: App.runtimeSettings
    readonly property bool browseOnly: !!controller && controller.obliqueView
    property var chunkEditor
    readonly property var regionImport: controller ? controller.regionImport : null
    readonly property bool importActive: !!regionImport && regionImport.active
    readonly property bool biomeDialogOpen: biomeDialog && biomeDialog.opened
    readonly property bool inputBlocked: !controller || controller.operationRunning || (!!regionImport
                                                                                        && regionImport.loading)
                                         || biomeDialogOpen
    property var terrainData
    property var globalData
    property bool showGrid: true
    property bool showCoordinates: false
    property bool showEntities: false
    property bool showSlimeChunks: false
    property bool showPortals: false
    property bool showPlayers: false
    property bool showVillages: false
    property bool showHsa: false
    property bool showDimensionBorder: false
    property bool showTerrainOutline: false
    property bool showRenderDebug: true
    property bool immersiveMode: false
    property bool selectionToolActive: false
    property real inputRightInset: 0
    property real bottomLeftReservedWidth: 0
    property real bottomLeftReservedHeight: 0
    readonly property real importPlacementReservedHeight: importPlacementOverlay.reservedHeight
    property bool hoverBlockActive: false
    property var hoverBlockInfo: ({})
    readonly property bool crosshairEnabled: !!App.settings && App.settings.showMapCrosshair
    property bool crosshairBlockActive: false
    property var crosshairBlockInfo: ({})
    property point lastHoverPosition: Qt.point(0, 0)
    property bool hasLastHoverPosition: false
    property real panInertia: canvas.sessionSettings.panInertia
    property point panVelocity: Qt.point(0, 0)
    property real lastPanSampleMs: 0
    property real lastPanMotionMs: 0
    property real lastInertiaTickMs: 0
    signal overlayRequested(var hit)
    signal chunkEditorRequested(int chunkX, int chunkZ, int dimension)
    signal voxelViewRequested(int chunkX, int chunkZ, int dimension)
    /// Both debug panels use the platform font.
    readonly property font debugFont: Qt.font({
                                                  pointSize: 8
                                              })

    function releaseInputFocus() {
        if (Window.activeFocusItem)
            Window.activeFocusItem.focus = false
        Qt.inputMethod.hide()
    }

    FileUrlDialog {
        id: importDialog
        title: qsTr("Import chunks")
        fileMode: FileDialog.OpenFile
        nameFilters: FileDialogSupport.regionFilters
        property int targetX: 0
        property int targetZ: 0
        property int dimension: 0
        property var owner: null
        onAccepted: {
            if (owner && owner === canvas.controller && owner.dimension === dimension)
                owner.beginImportAsync(selectedUrl, targetX, targetZ)
            owner = null
        }
        onRejected: owner = null
    }

    FileUrlDialog {
        id: exportDialog
        title: qsTr("Export selected chunks")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "bchks"
        nameFilters: FileDialogSupport.regionFilters
        onAccepted: {
            if (canvas.controller)
                canvas.controller.exportSelectionAsync(selectedUrl)
        }
    }

    MapBiomeDialog {
        id: biomeDialog
        parent: Overlay.overlay
        onBiomeAccepted: function (value) {
            if (canvas.controller)
                canvas.controller.setSelectionBiomeAsync(value)
        }
    }

    MapContextMenu {
        id: mapContextMenu
        operationEnabled: canvas.controller && !canvas.controller.operationRunning
        deleteOutsideEnabled: canvas.controller && canvas.controller.deleteOutsideAvailable
        inputBlocked: canvas.inputBlocked
        importActive: canvas.importActive

        onUnselectRequested: canvas.clearMapSelection()
        onDeleteSelectionRequested: canvas.deleteSelectedChunks()
        onDeleteOutsideSelectionRequested: canvas.deleteChunksOutsideSelection()
        onCreateVoidRequested: canvas.clearSelectedChunks()
        onSetBiomeRequested: canvas.openBiomePicker()
        onCopySelectionRequested: canvas.copySelectedChunks()
        onExportSelectionRequested: canvas.openChunkRegionExport()
        onPasteRequested: canvas.pasteAtRequestedPosition()
        onImportRequested: canvas.openChunkImportDialog()
        onCopyTextRequested: function (text) {
            if (canvas.controller)
                canvas.controller.copyText(text)
        }
        onVoxelViewRequested: canvas.requestVoxelView()
        onOverlayRequested: hit => canvas.overlayRequested(hit)
        onChunkEditorRequested: canvas.requestChunkEditor()
    }

    Connections {
        target: canvas.controller
        function onOperationFinished() {
            App.notifications.info(qsTr("Map operation completed"))
        }
        function onOperationFailed(message) {
            App.notifications.error(qsTr("Map operation failed"), "", String(message || ""))
        }
        function onDimensionChanged() {
            canvas.refreshHoverBlock(true)
        }
        function onCameraMoved() {
            if (canvas.browseOnly)
                return
            canvas.refreshHoverBlock(false)
            canvas.refreshCrosshairBlock(false)
        }
        function onStateChanged() {
            if (!canvas.browseOnly)
                canvas.refreshCrosshairBlock(false)
        }
        function onMapDataChanged(region, dimension) {
            if (canvas.hoverBlockActive && canvas.hoverBlockInfo.dimension === dimension)
                canvas.refreshHoverBlock(true)
            if (!canvas.browseOnly && canvas.crosshairBlockInfo.dimension === dimension)
                canvas.refreshCrosshairBlock(true)
        }
        function onBlockHeightsReady(chunks) {
            const info = mapStatusOverlay.positionInfo
            if (!mapStatusOverlay.positionActive || info.blockY !== undefined || info.dimension
                    !== canvas.controller.dimension || info.chunkX < chunks.x || info.chunkX >= chunks.x + chunks.width
                    || info.chunkZ < chunks.y || info.chunkZ >= chunks.y + chunks.height)
                return
            if (canvas.crosshairEnabled)
                canvas.refreshCrosshairBlock(false)
            else
                canvas.refreshHoverBlock(false)
        }
        function onWorldStateChanged() {
            canvas.refreshHoverBlock(true)
        }
    }

    Connections {
        target: canvas.regionImport
        function onActiveChanged() {
            canvas.stopPanInertia()
            mapTouchInput.cancelGesture()
            if (canvas.importActive)
                canvas.selectionToolActive = false
        }
    }

    function confirmImport() {
        if (controller)
            controller.confirmImport()
    }

    // Zoom steps come from MapViewState::zoomToAdjacentLevel():
    // ZOOM_SUBDIVISIONS_PER_OCTAVE equal steps inside each
    // power of two, so a step is a fixed fraction of the current octave instead
    // of an arbitrary multiplier.
    function zoomAnchorPoint(anchorX, anchorY) {
        return Qt.point(anchorX === undefined ? width / 2 : anchorX, anchorY === undefined ? height / 2 : anchorY)
    }
    function zoomIn(anchorX, anchorY) {
        if (!controller)
            return
        stopPanInertia()
        controller.zoomAdjacent(1, zoomAnchorPoint(anchorX, anchorY))
    }
    function zoomOut(anchorX, anchorY) {
        if (!controller)
            return
        stopPanInertia()
        controller.zoomAdjacent(-1, zoomAnchorPoint(anchorX, anchorY))
    }
    function centerOnInitialMapPosition() {
        if (!controller)
            return
        stopPanInertia()
        controller.centerOnInitialMapPosition()
    }
    function updateViewport() {
        if (controller)
            controller.setViewportSize(Qt.size(width, height))
        refreshCrosshairBlock(true)
    }
    function beginMapDrag() {
        terrainLayer.setDragActive(true)
    }
    function endMapDrag() {
        terrainLayer.setDragActive(false)
    }
    function panMapBy(dx, dy) {
        if (!controller || (dx === 0 && dy === 0))
            return
        controller.pan(dx, dy)
    }
    function stopPanInertia() {
        panInertiaTimer.stop()
        panVelocity = Qt.point(0, 0)
        lastPanSampleMs = 0
        lastPanMotionMs = 0
    }
    function updateHoverBlock(position, force) {
        if (!controller || inputBlocked) {
            clearHoverBlock()
            return
        }

        lastHoverPosition = position
        hasLastHoverPosition = true
        if (browseOnly && crosshairEnabled)
            return
        const info = browseOnly ? terrainLayer.obliqueBlockAt(position) : controller.blockInfoAt(position)
        const blockX = Number(info.blockX)
        const blockZ = Number(info.blockZ)
        const dimension = Number(info.dimension)
        if (!Number.isFinite(blockX) || !Number.isFinite(blockZ) || !Number.isFinite(dimension)) {
            hoverBlockActive = false
            hoverBlockInfo = ({})
            return
        }
        if (!force && hoverBlockActive && hoverBlockInfo.blockX === blockX && hoverBlockInfo.blockZ === blockZ
                && hoverBlockInfo.dimension === dimension && hoverBlockInfo.blockY === info.blockY)
            return
        hoverBlockInfo = info
        hoverBlockActive = true
    }
    function refreshHoverBlock(force) {
        if (hasLastHoverPosition)
            updateHoverBlock(lastHoverPosition, force)
    }
    function clearHoverBlock() {
        hoverBlockActive = false
        hasLastHoverPosition = false
        hoverBlockInfo = ({})
    }
    function refreshCrosshairBlock(force) {
        if (!controller || !crosshairEnabled) {
            crosshairBlockActive = false
            crosshairBlockInfo = ({})
            return
        }
        const center = Qt.point(width / 2, height / 2)
        const info = browseOnly ? (terrainLayer ? terrainLayer.obliqueBlockAt(center) : ({})) : controller.blockCoordinatesAt(
                                      center)
        const blockX = Number(info.blockX)
        const blockZ = Number(info.blockZ)
        const dimension = Number(info.dimension)
        if (!Number.isFinite(blockX) || !Number.isFinite(blockZ) || !Number.isFinite(dimension)) {
            crosshairBlockActive = false
            crosshairBlockInfo = ({})
            return
        }
        if (!force && crosshairBlockActive && crosshairBlockInfo.blockX === blockX && crosshairBlockInfo.blockZ
                === blockZ && crosshairBlockInfo.dimension === dimension && crosshairBlockInfo.blockY === info.blockY)
            return
        crosshairBlockInfo = info
        crosshairBlockActive = true
    }
    function beginPanGesture() {
        stopPanInertia()
        beginMapDrag()
        lastPanMotionMs = Date.now()
    }
    function updatePanGesture(dx, dy) {
        if (!controller || (dx === 0 && dy === 0))
            return
        panMapBy(dx, dy)

        const now = Date.now()
        if (lastPanSampleMs > 0) {
            const dt = Math.max(0.001, (now - lastPanSampleMs) / 1000)
            const sample = Qt.point(dx / dt, dy / dt)
            panVelocity = Qt.point(panVelocity.x * 0.55 + sample.x * 0.45, panVelocity.y * 0.55 + sample.y * 0.45)
        }
        lastPanSampleMs = now
        lastPanMotionMs = now
    }
    function endPanGesture() {
        endMapDrag()
        const now = Date.now()
        const strength = Math.max(0, Math.min(1, panInertia))
        const speed = Math.hypot(panVelocity.x, panVelocity.y)
        if (!controller || strength <= 0.001 || speed < 60 || now - lastPanMotionMs > 100) {
            stopPanInertia()
            return
        }

        const limitedSpeed = Math.min(speed, 4800)
        const scale = limitedSpeed / speed
        panVelocity = Qt.point(panVelocity.x * scale, panVelocity.y * scale)
        lastInertiaTickMs = now
        panInertiaTimer.start()
    }
    function stepPanInertia() {
        if (!controller) {
            stopPanInertia()
            return
        }
        const now = Date.now()
        const dt = Math.max(0.001, Math.min(0.05, (now - lastInertiaTickMs) / 1000))
        lastInertiaTickMs = now
        const strength = Math.max(0, Math.min(1, panInertia))
        const timeConstant = 0.08 + 0.52 * strength
        panMapBy(panVelocity.x * dt, panVelocity.y * dt)
        const decay = Math.exp(-dt / timeConstant)
        panVelocity = Qt.point(panVelocity.x * decay, panVelocity.y * decay)
        if (Math.hypot(panVelocity.x, panVelocity.y) < 45)
            stopPanInertia()
    }
    function openBiomePicker() {
        if (!controller)
            return
        const biomeId = hoverBlockActive ? hoverBlockInfo.biomeId : mapContextMenu.blockInfo.biomeId
        biomeDialog.openFor(controller.biomeOptions(), biomeId)
    }
    function copySelectedChunks() {
        if (controller)
            controller.copySelectionAsync()
    }
    function clearMapSelection() {
        if (controller)
            controller.clearSelection()
    }
    function deleteSelectedChunks() {
        if (controller)
            controller.deleteSelectionAsync()
    }
    function deleteChunksOutsideSelection() {
        if (controller)
            controller.deleteOutsideSelectionAsync()
    }
    function clearSelectedChunks() {
        if (controller)
            controller.createVoidSelectionAsync()
    }
    function pasteAtRequestedPosition() {
        const position = requestedChunkPosition()
        if (position && controller)
            controller.beginPasteAsync(position.chunkX, position.chunkZ)
    }
    function openChunkImportDialog() {
        const position = requestedChunkPosition()
        if (!position)
            return
        importDialog.targetX = position.chunkX
        importDialog.targetZ = position.chunkZ
        importDialog.dimension = position.dimension
        importDialog.owner = controller
        importDialog.open()
    }
    function openChunkRegionExport() {
        exportDialog.selectedFile = FileDialogSupport.selectedUrl(exportDialog, "chunkregion.bchks")
        exportDialog.open()
    }
    function openMapContextMenu(position) {
        if (browseOnly || inputBlocked || importActive)
            return
        stopPanInertia()
        mapContextMenu.overlayHits = mapOverlay.hitTest(position)
        mapContextMenu.insideSelection = controller.selectionContainsChunkAt(position)
        mapContextMenu.selectionRects = controller.selectionRectCount
        mapContextMenu.dimension = controller.dimension
        mapContextMenu.blockInfo = controller.blockInfoAt(position)
        const menuX = Math.max(0, Math.min(position.x, canvas.width - mapContextMenu.width))
        const menuY = Math.max(0, Math.min(position.y, canvas.height - mapContextMenu.height))
        mapContextMenu.popup(canvas, menuX, menuY)
    }
    function requestChunkEditor() {
        const position = requestedChunkPosition()
        if (position)
            chunkEditorRequested(position.chunkX, position.chunkZ, position.dimension)
    }
    function requestVoxelView() {
        const position = requestedChunkPosition()
        if (position)
            voxelViewRequested(position.chunkX, position.chunkZ, position.dimension)
    }
    function requestedChunkPosition() {
        const source = hoverBlockActive ? hoverBlockInfo : mapContextMenu.blockInfo
        return source && Number.isFinite(source.chunkX) && Number.isFinite(source.chunkZ) && Number.isFinite(
                    source.dimension) ? source : null
    }
    onWidthChanged: updateViewport()
    onHeightChanged: updateViewport()
    Component.onCompleted: updateViewport()
    onControllerChanged: {
        stopPanInertia()
        clearHoverBlock()
        if (mapTouchInput)
            mapTouchInput.cancelGesture()
        updateViewport()
    }
    onBrowseOnlyChanged: {
        stopPanInertia()
        selectionToolActive = false
        if (mapTouchInput)
            mapTouchInput.cancelGesture()
        if (terrainLayer) {
            refreshHoverBlock(true)
            refreshCrosshairBlock(true)
        }
    }
    onCrosshairEnabledChanged: {
        refreshCrosshairBlock(true)
        if (browseOnly && !crosshairEnabled)
            refreshHoverBlock(true)
    }
    onInputRightInsetChanged: {
        stopPanInertia()
        refreshHoverBlock(true)
        if (mapTouchInput)
            mapTouchInput.cancelGesture()
    }
    onVisibleChanged: if (!visible) {
                          stopPanInertia()
                          clearHoverBlock()
                          crosshairBlockActive = false
                          crosshairBlockInfo = ({})
                          mapTouchInput.cancelGesture()
                          if (controller && controller.selectionDragging)
                              controller.cancelSelectionDrag()
                          if (controller)
                              controller.endImportDrag()
                      } else {
                          refreshCrosshairBlock(true)
                      }
    onInputBlockedChanged: {
        if (!inputBlocked)
            return
        clearHoverBlock()
        stopPanInertia()
        if (mapTouchInput)
            mapTouchInput.cancelGesture()
        if (controller && controller.selectionDragging)
            controller.cancelSelectionDrag()
    }
    onSelectionToolActiveChanged: {
        if (mapTouchInput)
            mapTouchInput.cancelGesture()
        if (selectionToolActive)
            stopPanInertia()
        else if (controller && controller.selectionDragging)
            controller.cancelSelectionDrag()
    }

    Timer {
        id: panInertiaTimer
        interval: 16
        repeat: true
        onTriggered: canvas.stepPanInertia()
    }

    Rectangle {
        anchors.fill: parent
        color: {
            if (canvas.browseOnly && canvas.controller) {
                if (canvas.controller.dimension === 1)
                    return "#210909"
                if (canvas.controller.dimension === 2)
                    return "#090c14"
            }
            return terrainLayer.hasData ? Theme.map : Theme.surfaceAlt
        }
    }

    TerrainQuickItem {
        id: terrainLayer
        anchors.fill: parent
        z: 1
        controller: canvas.controller
        provider: canvas.terrainData
        metricsEnabled: canvas.showRenderDebug
        terrainOutline: canvas.showTerrainOutline
        obliqueGrid: canvas.browseOnly && canvas.showGrid ? canvas.sessionSettings.gridLineColor : "transparent"
        onObliqueFrameChanged: {
            if (canvas.crosshairEnabled)
                canvas.refreshCrosshairBlock(false)
            else
                canvas.refreshHoverBlock(false)
            coordinateLabels.rebuild()
        }
        checkerColor: canvas.sessionSettings.tileColorScheme === "light" ? "#ffffff" : "#141414"
        checkerAlternateColor: canvas.sessionSettings.tileColorScheme === "light" ? "#eeeeee" : "#282828"
    }

    // Keeps publishing the camera actually applied by the terrain node so the
    // coordinate labels stay in step with a held LOD frame.
    MapOverlayQuickItem {
        id: mapOverlay
        visible: !canvas.browseOnly
        anchors.fill: parent
        z: 2
        controller: canvas.controller
        cameraSource: terrainLayer
        provider: canvas.terrainData
        globalData: canvas.globalData
        chunkEditor: canvas.chunkEditor
        entitiesVisible: !canvas.browseOnly && canvas.showEntities
        slimeChunksVisible: !canvas.browseOnly && canvas.showSlimeChunks
        portalsVisible: !canvas.browseOnly && canvas.showPortals
        playersVisible: !canvas.browseOnly && canvas.showPlayers
        villagesVisible: !canvas.browseOnly && canvas.showVillages
        hsaVisible: !canvas.browseOnly && canvas.showHsa
        dimensionBorderVisible: !canvas.browseOnly && canvas.showDimensionBorder
        actorRenderStyle: canvas.sessionSettings.actorRenderStyle
        gridVisible: canvas.showGrid
        gridColor: canvas.sessionSettings.gridLineColor
        selectionColor: canvas.sessionSettings.mapSelectionColor
    }

    MapCoordinateLabels {
        id: coordinateLabels
        anchors.fill: parent
        z: 3
        centerX: mapOverlay.viewCenterX
        centerZ: mapOverlay.viewCenterZ
        pixelsPerChunk: mapOverlay.viewScale
        labelsVisible: canvas.showCoordinates
        obliqueOverlay: canvas.browseOnly ? terrainLayer : null
    }

    function choosePng(area, pixelsPerChunk, transparent) {
        stopPanInertia()
        pngFile.area = area
        pngFile.pixelsPerChunk = pixelsPerChunk
        pngFile.transparent = transparent
        pngFile.selectedFile = FileDialogSupport.selectedUrl(pngFile, "map.png")
        pngFile.open()
    }

    FileUrlDialog {
        id: pngFile
        property int area
        property int pixelsPerChunk
        property bool transparent
        title: qsTr("Export PNG")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: FileDialogSupport.pngFilters
        onAccepted: {
            if (!png.start(canvas.controller, selectedUrl, area, pixelsPerChunk, transparent,
                           canvas.showTerrainOutline))
                App.notifications.error(qsTr("Could not start the map export."))
        }
    }

    MapPngExport {
        id: png
    }

    readonly property bool exportingMap: !!controller && controller.exportingMap
    Timer {
        id: exportTimer
        property real percent: 0
        interval: 100
        repeat: true
        triggeredOnStart: true
        running: canvas.exportingMap
        onTriggered: percent = canvas.controller ? canvas.controller.mapExportProgress() : 0
    }

    Popup {
        parent: Overlay.overlay
        width: parent ? parent.width : 0
        height: parent ? parent.height : 0
        visible: canvas.exportingMap
        padding: 0
        modal: true
        focus: true
        closePolicy: Popup.NoAutoClose
        background: Rectangle {
            color: Theme.background
        }
        contentItem: AppBusyOverlay {
            active: canvas.exportingMap
            text: canvas.controller ? canvas.controller.operationText : ""
            progress: exportTimer.percent
            detail: Math.floor(exportTimer.percent) + "%"
            AppButton {
                anchors.horizontalCenter: parent.horizontalCenter
                y: Math.min(parent.height - height, parent.height / 2 + Theme.ui(80))
                text: qsTr("Cancel")
                onClicked: canvas.controller.cancelMapExport()
            }
        }
    }

    AppBusyOverlay {
        anchors.fill: parent
        z: 20
        active: canvas.inputBlocked && !canvas.exportingMap && !canvas.biomeDialogOpen && !!canvas.controller
        text: canvas.regionImport && canvas.regionImport.loading ? qsTr("Loading region…") : (canvas.controller ? canvas.controller.operationText :
                                                                                                                  "")
    }

    MapImportPlacementOverlay {
        id: importPlacementOverlay
        anchors.fill: parent
        z: 10
        regionImport: canvas.regionImport
        inputBlocked: canvas.inputBlocked
        inputRightInset: canvas.inputRightInset
        onCancelRequested: if (canvas.controller)
                               canvas.controller.cancelImport()
        onConfirmRequested: canvas.confirmImport()
    }

    Connections {
        target: canvas.terrainData
        function onTilesReset() {
            if (!canvas.browseOnly) {
                canvas.refreshHoverBlock(true)
                canvas.refreshCrosshairBlock(true)
            }
        }
        function onWindowRefilled(blocksPerTexel) {
            mapOverlay.update()
        }
    }

    // Pointer handlers only forward camera gestures to MapController. Grid,
    // overlays and selection all use that single shared camera state.
    // Suspend mouse handlers during real touches, including synthesized mouse
    // events, so they cannot interrupt the touch area's exclusive grab.

    Item {
        id: mapInputRegion
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.bottomMargin: importPlacementOverlay.reservedHeight
        anchors.left: parent.left
        width: Math.max(0, canvas.width - canvas.inputRightInset)
        z: 4

        HoverHandler {
            id: mapHover
            enabled: !canvas.inputBlocked && !canvas.importActive
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onHoveredChanged: {
                if (hovered)
                    canvas.updateHoverBlock(point.position, true)
                else
                    canvas.clearHoverBlock()
            }
            onPointChanged: if (hovered)
                                canvas.updateHoverBlock(point.position, false)
        }

        TapHandler {
            enabled: !canvas.inputBlocked && mapTouchInput.pointCount === 0
            acceptedDevices: PointerDevice.Mouse
            acceptedButtons: Qt.RightButton
            onTapped: function (eventPoint) {
                canvas.releaseInputFocus()
                canvas.openMapContextMenu(eventPoint.position)
            }
        }

        TapHandler {
            enabled: !canvas.inputBlocked && mapTouchInput.pointCount === 0
            acceptedDevices: PointerDevice.Mouse
            acceptedButtons: Qt.LeftButton
            onPressedChanged: if (pressed) {
                                  canvas.releaseInputFocus()
                                  canvas.stopPanInertia()
                              }
            onLongPressed: canvas.openMapContextMenu(point.position)
        }

        DragHandler {
            id: mapDragHandler
            enabled: !canvas.inputBlocked && mapTouchInput.pointCount === 0
            target: null
            acceptedDevices: PointerDevice.Mouse
            acceptedButtons: Qt.LeftButton
            property point lastTranslation: Qt.point(0, 0)
            property bool movingImport: false
            function localPosition(scenePosition) {
                return canvas.mapFromItem(null, scenePosition.x, scenePosition.y)
            }
            onActiveChanged: {
                if (active) {
                    canvas.stopPanInertia()
                    movingImport = canvas.importActive && canvas.controller.beginImportDragAt(localPosition(
                                                                                                  centroid.scenePressPosition))
                    if (movingImport)
                        canvas.controller.updateImportDragAt(localPosition(centroid.scenePosition))
                    else
                        canvas.beginPanGesture()
                } else if (movingImport) {
                    if (canvas.controller)
                        canvas.controller.endImportDrag()
                    movingImport = false
                } else {
                    canvas.endPanGesture()
                }
                lastTranslation = Qt.point(0, 0)
            }
            onTranslationChanged: {
                if (!active || !canvas.controller)
                    return
                const panDelta = Qt.point(translation.x - lastTranslation.x, translation.y - lastTranslation.y)
                lastTranslation = translation
                if (movingImport)
                    canvas.controller.updateImportDragAt(localPosition(centroid.scenePosition))
                else
                    canvas.updatePanGesture(panDelta.x, panDelta.y)
            }
        }

        // Middle-button drag creates or edits the shared chunk selection.
        DragHandler {
            id: selectionDragHandler
            enabled: !canvas.browseOnly && !canvas.inputBlocked && !canvas.importActive && mapTouchInput.pointCount
                     === 0
            target: null
            acceptedDevices: PointerDevice.Mouse
            acceptedButtons: Qt.MiddleButton
            property bool selecting: false

            function localPosition() {
                return canvas.mapFromItem(null, centroid.scenePosition.x, centroid.scenePosition.y)
            }

            onActiveChanged: {
                if (!canvas.controller)
                    return
                if (active) {
                    canvas.releaseInputFocus()
                    canvas.stopPanInertia()
                    selecting = true
                    canvas.controller.beginSelectionDragAt(localPosition())
                } else if (selecting) {
                    selecting = false
                    canvas.controller.finishSelectionDrag()
                }
            }
            onTranslationChanged: {
                if (active && selecting && canvas.controller)
                    canvas.controller.updateSelectionDragAt(localPosition())
            }
        }

        AppTouchGestureArea {
            id: mapTouchInput
            anchors.fill: parent
            enabled: !canvas.inputBlocked
            longPressEnabled: !canvas.browseOnly && !canvas.importActive
            property int activePoints: 0
            property bool selecting: false
            property bool movingImport: false
            property bool cameraOnlySequence: false

            onPointCountChanged: if (pointCount === 0)
                                     cameraOnlySequence = false
            onContactStarted: {
                canvas.releaseInputFocus()
                canvas.stopPanInertia()
                if (pointCount >= 2)
                    cameraOnlySequence = true
            }
            onLongPressed: function (position) {
                canvas.openMapContextMenu(position)
            }
            onManipulationStarted: function (points, position) {
                activePoints = points
                movingImport = points === 1 && canvas.importActive && !cameraOnlySequence
                        && canvas.controller.beginImportDragAt(startPosition)
                selecting = !canvas.browseOnly && points === 1 && !canvas.importActive && canvas.selectionToolActive &&
                        !cameraOnlySequence
                if (movingImport) {
                    canvas.stopPanInertia()
                } else if (selecting) {
                    canvas.beginMapDrag()
                    canvas.controller.beginSelectionDragAt(position)
                } else if (points === 1) {
                    canvas.beginPanGesture()
                } else {
                    canvas.beginMapDrag()
                }
            }
            onManipulationUpdated: function (points, previous, position, scale) {
                if (!canvas.controller)
                    return
                if (movingImport)
                    canvas.controller.updateImportDragAt(position)
                else if (selecting)
                    canvas.controller.updateSelectionDragAt(position)
                else if (points === 1)
                    canvas.updatePanGesture(position.x - previous.x, position.y - previous.y)
                else
                    canvas.controller.transformGesture(scale, previous, position)
            }
            onManipulationFinished: function (canceled) {
                if (movingImport && canvas.controller)
                    canvas.controller.endImportDrag()
                if (selecting && canvas.controller) {
                    if (canceled)
                        canvas.controller.cancelSelectionDrag()
                    else
                        canvas.controller.finishSelectionDrag()
                }
                if (!canceled && activePoints === 1 && !selecting && !movingImport)
                    canvas.endPanGesture()
                else {
                    canvas.endMapDrag()
                    canvas.stopPanInertia()
                }
                activePoints = 0
                selecting = false
                movingImport = false
            }
        }

        WheelHandler {
            id: mapWheelHandler
            enabled: !canvas.inputBlocked && !mapDragHandler.active && mapTouchInput.pointCount === 0
            acceptedDevices: PointerDevice.Mouse
            acceptedModifiers: Qt.NoModifier
            // One ladder step per notch. High-resolution wheels and touchpads deliver
            // many small deltas per gesture, so those accumulate into whole notches
            // instead of firing a step each: a single scroll would otherwise run all
            // the way to the zoom floor.
            property real wheelDelta: 0
            readonly property int notchSize: 120
            readonly property int maxStepsPerEvent: 4
            onWheel: function (event) {
                const wheelAmount = event.angleDelta.y
                if (!canvas.controller || wheelAmount === 0) {
                    event.accepted = false
                    return
                }
                canvas.stopPanInertia();
                // A leftover fraction from the other direction would swallow the
                // first notch of a reversal, so a change of direction starts clean.
                if (wheelDelta !== 0 && (wheelAmount > 0) !== (wheelDelta > 0))
                    wheelDelta = 0
                wheelDelta += wheelAmount
                let steps = Math.trunc(wheelDelta / notchSize)
                if (steps !== 0) {
                    wheelDelta -= steps * notchSize
                    steps = Math.max(-maxStepsPerEvent, Math.min(maxStepsPerEvent, steps));
                    // WheelEvent exposes x/y (in this item's coordinates); it has no
                    // `position` property, and passing undefined would anchor the
                    // zoom at the view's top-left corner instead of the cursor.
                    const anchor = Qt.point(event.x, event.y)
                    for (let i = 0; i < Math.abs(steps); ++i)
                        canvas.controller.zoomAdjacent(steps > 0 ? 1 : -1, anchor)
                }
                event.accepted = true
            }
        }
    }

    AppCard {
        id: mapStatusOverlay
        visible: !canvas.immersiveMode && !!canvas.controller && canvas.sessionSettings.showMapStatusBar
        z: 6
        readonly property real edgeMargin: Theme.gapLarge
        readonly property real innerPadding: Theme.gapMedium
        readonly property bool isAndroid: Qt.platform.os === "android"
        readonly property bool positionActive: {
            if (canvas.crosshairEnabled)
                return canvas.crosshairBlockActive
            return !isAndroid && canvas.hoverBlockActive
        }
        readonly property var positionInfo: canvas.crosshairEnabled ? canvas.crosshairBlockInfo : canvas.hoverBlockInfo
        // Matches the height of the layer toolbar in WorldWorkspace.
        readonly property real toolbarHeight: (Theme.touch ? Theme.controlHeight : 32) + Theme.gapSmall * 2
        readonly property int statusFontSize: Theme.fontSmall
        readonly property real availableWidth: Math.max(0, parent.width - canvas.inputRightInset - edgeMargin * 2)
        readonly property real sameRowAvailableWidth: Math.max(0, parent.width - canvas.inputRightInset - canvas.bottomLeftReservedWidth
                                                               - edgeMargin * 2)
        readonly property string positionText: {
            if (!positionActive)
                return "--,--,--/--,--"
            return "%1,%2,%3/%4,%5".arg(positionInfo.blockX).arg(positionInfo.blockY ?? "--").arg(
                        positionInfo.blockZ).arg(positionInfo.chunkX).arg(positionInfo.chunkZ)
        }
        readonly property string countsText: {
            if (canvas.browseOnly)
                return canvas.controller.selectionRectCount === 1 ? "Sel:%1".arg(canvas.controller.selectionChunkCount) :
                                                                    ""
            return "Sel:%1 Modify:%2 Del:%3".arg(canvas.controller.selectionChunkCount).arg(
                        canvas.controller.modifiedChunkCount).arg(canvas.controller.deletedChunkCount)
        }
        readonly property real contentWidth: Math.max(positionMetrics.advanceWidth, countsMetrics.advanceWidth)
        readonly property real desiredWidth: Math.min(Math.max(Theme.ui(172), contentWidth + innerPadding * 2),
                                                      availableWidth)
        readonly property bool stackAboveToolbar: canvas.bottomLeftReservedWidth > 0 && desiredWidth
                                                  > sameRowAvailableWidth && importPlacementOverlay.reservedHeight === 0
        width: desiredWidth
        height: Math.max(toolbarHeight, statusColumn.implicitHeight + Theme.gapTiny * 2)
        x: Math.max(edgeMargin, parent.width - canvas.inputRightInset - edgeMargin - width)
        y: Math.max(edgeMargin, parent.height - importPlacementOverlay.reservedHeight - (stackAboveToolbar
                                                                                         ? canvas.bottomLeftReservedHeight :
                                                                                           0) - edgeMargin - height)
        color: Theme.surface
        radius: Theme.radiusLarge
        border.width: Theme.borderWidth
        border.color: Theme.border
        clip: true

        TextMetrics {
            id: positionMetrics
            font.family: "JetBrains Mono"
            font.pixelSize: mapStatusOverlay.statusFontSize
            text: mapStatusOverlay.positionText
        }
        TextMetrics {
            id: countsMetrics
            font.family: "JetBrains Mono"
            font.pixelSize: mapStatusOverlay.statusFontSize
            text: mapStatusOverlay.countsText
        }

        Column {
            id: statusColumn
            x: mapStatusOverlay.innerPadding
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - mapStatusOverlay.innerPadding * 2
            spacing: 0

            Text {
                width: parent.width
                text: mapStatusOverlay.positionText
                color: Theme.text
                font.family: "JetBrains Mono"
                font.pixelSize: mapStatusOverlay.statusFontSize
                elide: Text.ElideRight
            }
            Row {
                visible: !canvas.browseOnly || canvas.controller.selectionRectCount === 1
                width: parent.width
                Text {
                    text: "Sel:%1 ".arg(canvas.controller.selectionChunkCount)
                    color: Theme.text
                    font.family: "JetBrains Mono"
                    font.pixelSize: mapStatusOverlay.statusFontSize
                }
                Text {
                    visible: !canvas.browseOnly
                    text: "Modify:%1 ".arg(canvas.controller.modifiedChunkCount)
                    color: canvas.controller.modifiedChunkCount > 0 ? Theme.danger : Theme.text
                    font.family: "JetBrains Mono"
                    font.pixelSize: mapStatusOverlay.statusFontSize
                }
                Text {
                    visible: !canvas.browseOnly
                    text: "Del:%1".arg(canvas.controller.deletedChunkCount)
                    color: canvas.controller.deletedChunkCount > 0 ? Theme.danger : Theme.text
                    font.family: "JetBrains Mono"
                    font.pixelSize: mapStatusOverlay.statusFontSize
                }
            }
        }
    }

    Item {
        id: mapCrosshair
        anchors.centerIn: parent
        width: Theme.ui(20)
        height: width
        visible: canvas.crosshairEnabled
        z: 5

        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: 3
            color: "#999999"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 3
            height: parent.height
            color: "#999999"
        }
    }

    MapRenderDebugPanel {
        anchors.fill: parent
        z: 5
        visible: canvas.showRenderDebug
        terrainLayer: terrainLayer
        mapOverlay: mapOverlay
        terrainData: canvas.terrainData
        debugFont: canvas.debugFont
    }
}
