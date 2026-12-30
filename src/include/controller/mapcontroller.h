#ifndef BEDROCKMAP_MAPCONTROLLER_H
#define BEDROCKMAP_MAPCONTROLLER_H

#include <QByteArray>
#include <QFutureWatcher>
#include <QObject>
#include <QPointF>
#include <QRect>
#include <QRegion>
#include <QSize>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

#include "bedrock_key.h"
#include "controller/regionimportcontroller.h"
#include "model/mapviewstate.h"
#include "render/mapexportrequest.h"

class AsyncLevelLoader;
struct ChunkEditResult;
class AppContext;

/// Commands and observable state for one map view.
///
/// This class contains no dialog or rendering code. QML controls and map items
/// use it as the map's command and state interface.
class MapController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool obliqueView READ obliqueView WRITE setObliqueView NOTIFY stateChanged)
    Q_PROPERTY(int dimension READ dimension NOTIFY dimensionChanged)
    Q_PROPERTY(int layer READ layer NOTIFY stateChanged)
    Q_PROPERTY(bool transparentVoid READ transparentVoid WRITE setTransparentVoid NOTIFY transparentVoidChanged)
    /// Per-world overlay switches keyed by their magic_enum names. Each value
    /// contains the numeric enum type and enabled state.
    Q_PROPERTY(QVariantMap overlays READ overlays NOTIFY overlaysChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool selectionDragging READ selectionDragging NOTIFY selectionChanged)
    Q_PROPERTY(int selectionMode READ selectionMode WRITE setSelectionMode NOTIFY selectionModeChanged)
    Q_PROPERTY(int selectionChunkCount READ selectionChunkCount NOTIFY selectionChanged)
    Q_PROPERTY(int selectionRectCount READ selectionRectCount NOTIFY selectionChanged)
    Q_PROPERTY(int modifiedChunkCount READ modifiedChunkCount NOTIFY modificationStateChanged)
    Q_PROPERTY(int deletedChunkCount READ deletedChunkCount NOTIFY modificationStateChanged)
    Q_PROPERTY(bool deleteOutsideAvailable READ deleteOutsideAvailable NOTIFY deleteOutsideAvailableChanged)
    Q_PROPERTY(QString operationText READ operationText NOTIFY operationChanged)
    Q_PROPERTY(bool operationRunning READ operationRunning NOTIFY operationChanged)
    Q_PROPERTY(RegionImportController* regionImport READ regionImport CONSTANT)

   public:
    explicit MapController(MapViewState& map_view_state, AppContext& context, QObject* parent = nullptr);
    ~MapController() override;

    [[nodiscard]] const setting::Settings& settings() const { return map_view_state_.settings(); }
    [[nodiscard]] int dimension() const;
    [[nodiscard]] bool obliqueView() const { return map_view_state_.obliqueView(); }
    void setObliqueView(bool enabled);
    /// MapRenderOptions::LayerType the map is showing (0 = terrain, 1 = biomes, 2 = caves).
    [[nodiscard]] int layer() const;
    [[nodiscard]] bool transparentVoid() const;
    [[nodiscard]] QVariantMap overlays() const;
    [[nodiscard]] MapCameraState cameraState() const;
    [[nodiscard]] Q_INVOKABLE QSize screenshotSize(int area, int pixelsPerChunk) const;
    using ExportJob = std::function<QString(AsyncLevelLoader&, const MapExportJob&, MapExportProgress&)>;
    bool startPngExport(int area, const MapOutputConfig& output, bool outline, ExportJob job);
    Q_PROPERTY(int maxPngWidth READ maxPngWidth CONSTANT)
    [[nodiscard]] int maxPngWidth() const { return MapOutputConfig::maxPngWidth; }
    Q_INVOKABLE void cancelMapExport();
    Q_INVOKABLE double mapExportProgress() const;
    Q_PROPERTY(bool exportingMap READ exportingMap NOTIFY operationChanged)
    bool exportingMap() const { return bool(export_progress_); }
    [[nodiscard]] bool hasSelection() const;
    [[nodiscard]] int selectionMode() const;
    [[nodiscard]] int selectionChunkCount() const;
    [[nodiscard]] int selectionRectCount() const;
    [[nodiscard]] int modifiedChunkCount() const;
    [[nodiscard]] int deletedChunkCount() const;
    [[nodiscard]] bool deleteOutsideAvailable() const;
    [[nodiscard]] bool selectionDragging() const;
    [[nodiscard]] QVector<QRect> selectionRects() const;
    [[nodiscard]] QRect selectionDragRect() const;
    [[nodiscard]] QRect rectangularSelection() const;
    [[nodiscard]] bool operationRunning() const { return !operation_name_.isEmpty(); }
    [[nodiscard]] QString operationText() const { return operation_text_; }
    [[nodiscard]] Q_INVOKABLE bool selectionContainsChunkAt(const QPointF& view_position) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap blockCoordinatesAt(const QPointF& view_position) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap blockInfoAt(const QPointF& view_position) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap voxelViewArea() const;
    [[nodiscard]] RegionImportController* regionImport() { return &region_import_; }
    Q_INVOKABLE bool beginImportAsync(const QUrl& source, int chunkX, int chunkZ);
    Q_INVOKABLE bool beginPasteAsync(int chunkX, int chunkZ);
    Q_INVOKABLE bool beginImportDragAt(const QPointF& position);
    Q_INVOKABLE void updateImportDragAt(const QPointF& position);
    Q_INVOKABLE void endImportDrag();
    Q_INVOKABLE bool confirmImport();
    Q_INVOKABLE void cancelImport();
    void setEditingBlocked(bool blocked) { editing_blocked_ = blocked; }

    /// Report the usable terrain slice count for devices without a full overview.
    void setTerrainLayerBudget(int layers);
    Q_INVOKABLE void setViewportSize(const QSize& size);
    Q_INVOKABLE void setDimension(int dimension);
    Q_INVOKABLE void transformGesture(qreal factor, const QPointF& previous, const QPointF& position);
    Q_INVOKABLE void zoomAdjacent(int direction, const QPointF& anchor = {});
    Q_INVOKABLE void pan(qreal dx, qreal dy);
    Q_INVOKABLE void gotoBlock(int x, int z);
    Q_INVOKABLE void centerOnInitialMapPosition();
    Q_INVOKABLE void setLayer(int layer);
    Q_INVOKABLE void setTransparentVoid(bool enabled);
    Q_INVOKABLE void setOverlay(int type, bool enabled);
    Q_INVOKABLE void toggleOverlay(int type);
    Q_INVOKABLE void setSelectionMode(int mode);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void beginSelectionDragAt(const QPointF& view_position);
    Q_INVOKABLE void updateSelectionDragAt(const QPointF& view_position);
    Q_INVOKABLE void finishSelectionDrag();
    Q_INVOKABLE void cancelSelectionDrag();
    Q_INVOKABLE bool deleteSelectionAsync();
    Q_INVOKABLE bool deleteOutsideSelectionAsync();
    Q_INVOKABLE bool createVoidSelectionAsync();
    Q_INVOKABLE bool setSelectionBiomeAsync(int biome);
    Q_INVOKABLE bool copySelectionAsync();
    Q_INVOKABLE bool exportSelectionAsync(const QUrl& destination);
    [[nodiscard]] Q_INVOKABLE QVariantList biomeOptions() const;
    [[nodiscard]] Q_INVOKABLE QVariantList customDimensionOptions() const;
    [[nodiscard]] Q_INVOKABLE QVariantMap mapFilterOptions() const;
    Q_INVOKABLE bool applyMapFilterOptions(const QVariantMap& options);
    QFuture<void> prepareClose();
    void waitForOperation();
    Q_INVOKABLE void copyText(const QString& text) const;
    void setLevelLoader(AsyncLevelLoader* loader);
   signals:
    void dimensionChanged();
    void transparentVoidChanged();
    void overlaysChanged();
    /// High-frequency camera-only notification used by renderers during drag.
    /// It avoids reevaluating every QML property binding on each mouse move.
    void cameraMoved();
    void stateChanged();
    void selectionChanged();
    void selectionModeChanged();
    void modificationStateChanged();
    void deleteOutsideAvailableChanged();
    void operationChanged();
    void operationFinished();
    void operationFailed(const QString& message);
    void mapDataChanged(const QRegion& region, int dimension);
    void blockHeightsReady(const QRect& chunks);
    void mapFilterChanged();
    void worldStateChanged();

   private:
    [[nodiscard]] QVariantMap blockAt(const QPointF& view_position, bool includeDetails) const;
    /// Re-apply the configured zoom limits for the current loader state.
    void applyZoomLimits();
    [[nodiscard]] bool centerOnBlockPosition(qreal x, qreal z);

    struct SelectionOperationResult {
        bool success{false};
        QString error;
        QByteArray clipboard;
        bool imported{false};
        std::size_t affectedRegions{};

        static SelectionOperationResult fromEdit(const ChunkEditResult& edit, QString error);

        static SelectionOperationResult status(bool success, QString error = {}) { return {success, std::move(error), {}}; }

        static SelectionOperationResult withClipboard(QByteArray clipboard) { return {true, {}, std::move(clipboard)}; }
    };
    using SelectionOperation = std::function<SelectionOperationResult(AsyncLevelLoader&, const QRegion&, int)>;
    bool startSelectionOperation(QString text, SelectionOperation operation, QString action);
    bool startRegionOperation(QString text, SelectionOperation operation, const QRegion& region, int dimension, QString action);
    void finishSelectionOperation();

    MapViewState& map_view_state_;
    int terrain_layer_budget_{0};
    AppContext& context_;
    RegionImportController region_import_;
    AsyncLevelLoader* loader_{nullptr};
    QFutureWatcher<SelectionOperationResult> operation_watcher_;
    QString operation_text_;
    QRegion operation_region_;
    QString operation_name_;
    MapExportEntry exportEntry(int area, bool outline) const;
    std::shared_ptr<MapExportProgress> export_progress_;
    int operation_dimension_{0};
    bool editing_blocked_{false};
    bool initial_position_applied_{false};
};

#endif  // BEDROCKMAP_MAPCONTROLLER_H
