#ifndef BEDROCKMAP_TERRAINQUICKITEM_H
#define BEDROCKMAP_TERRAINQUICKITEM_H

#include <QtQml/qqmlregistration.h>

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QRect>
#include <QRegion>
#include <QTimer>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "controller/mapcontroller.h"
#include "maprenderstate.h"
#include "obliquerenderer.h"
#include "render/gpurenderoptions.h"
#include "render/rendertimings.h"
#include "render/terraindataprovider.h"
#include "render/terraintiles.h"
#include "topdownrenderer.h"

/// Scene Graph terrain layer backed by renderer-neutral surface snapshots.
class TerrainQuickItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(MapController* controller READ controller WRITE setController NOTIFY controllerChanged)
    Q_PROPERTY(TerrainDataProvider* provider READ provider WRITE setProvider NOTIFY providerChanged)
    Q_PROPERTY(bool hasData READ hasData NOTIFY hasDataChanged)
    Q_PROPERTY(QColor checkerColor READ checkerColor WRITE setCheckerColor NOTIFY checkerColorChanged)
    Q_PROPERTY(QColor checkerAlternateColor READ checkerAlternateColor WRITE setCheckerAlternateColor NOTIFY checkerAlternateColorChanged)
    Q_PROPERTY(bool metricsEnabled READ metricsEnabled WRITE setMetricsEnabled NOTIFY metricsEnabledChanged)
    /// Contrasting outline where terrain meets missing chunks or void. Hidden when zoomed out.
    Q_PROPERTY(QColor obliqueGrid READ obliqueGrid WRITE setObliqueGrid NOTIFY obliqueGridChanged)
    Q_PROPERTY(bool terrainOutline READ terrainOutline WRITE setTerrainOutline NOTIFY terrainOutlineChanged)
    Q_PROPERTY(QString timingText READ timingText NOTIFY metricsChanged)
    Q_PROPERTY(QString graphicsInfo READ graphicsInfo NOTIFY metricsChanged)
    Q_PROPERTY(double framesPerSecond READ framesPerSecond NOTIFY metricsChanged)
    Q_PROPERTY(int terrainSlotCount READ terrainSlotCount NOTIFY metricsChanged)
    Q_PROPERTY(int loadingSlotCount READ loadingSlotCount NOTIFY metricsChanged)
    Q_PROPERTY(int emptySlotCount READ emptySlotCount NOTIFY metricsChanged)
    Q_PROPERTY(int blocksPerTexel READ blocksPerTexel NOTIFY metricsChanged)
    /// Tiles uploaded into the texture arrays on the last painted frame.
    Q_PROPERTY(int uploadedTiles READ uploadedTiles NOTIFY metricsChanged)
    /// Slots along one atlas edge at the current level, uploads since the world
    /// opened, and the tiles/uploads still waiting for the GPU.
    Q_PROPERTY(int atlasSlotsPerSide READ atlasSlotsPerSide NOTIFY metricsChanged)

   public:
    explicit TerrainQuickItem(QQuickItem* parent = nullptr);
    [[nodiscard]] QString timingText() const { return timing_text_; }
    [[nodiscard]] QString graphicsInfo() const { return timings_->graphicsInfo(); }
    [[nodiscard]] double framesPerSecond() const { return frames_per_second_; }
    Q_INVOKABLE QVariantMap obliqueBlockAt(QPointF point) const;
    Q_INVOKABLE QVariantList obliqueLabels() const { return oblique_.labels(); }
    QColor obliqueGrid() const { return oblique_grid_; }
    void setObliqueGrid(const QColor& color);
    Q_INVOKABLE void resetTimings() { timings_->reset(); }
    Q_INVOKABLE void copyDebugText(const QString& text) const;
    Q_INVOKABLE void setDragActive(bool active);
    [[nodiscard]] MapController* controller() const { return controller_; }
    [[nodiscard]] TerrainDataProvider* provider() const { return provider_; }
    [[nodiscard]] bool hasData() const { return has_data_; }
    [[nodiscard]] QColor checkerColor() const { return checker_color_; }
    [[nodiscard]] QColor checkerAlternateColor() const { return checker_alternate_color_; }
    void setCheckerColor(const QColor& color);
    void setCheckerAlternateColor(const QColor& color);
    [[nodiscard]] bool terrainOutline() const { return terrain_outline_; }
    void setTerrainOutline(bool enabled);
    [[nodiscard]] std::shared_ptr<MapRenderState> renderState() const { return render_state_; }
    [[nodiscard]] bool metricsEnabled() const { return metrics_enabled_.load(std::memory_order_relaxed); }
    [[nodiscard]] int terrainSlotCount() const { return display_metrics_.terrainSlots; }
    [[nodiscard]] int loadingSlotCount() const { return display_metrics_.loadingSlots; }
    [[nodiscard]] int emptySlotCount() const { return display_metrics_.emptySlots; }
    /// World blocks one atlas texel covers, i.e. the current atlas level.
    [[nodiscard]] int blocksPerTexel() const { return display_metrics_.blocksPerTexel; }
    [[nodiscard]] int uploadedTiles() const { return display_metrics_.uploadedTiles; }
    [[nodiscard]] int atlasSlotsPerSide() const { return display_metrics_.atlasSlotsPerSide; }
    void setMetricsEnabled(bool enabled);
    void setController(MapController* controller);
    void setProvider(TerrainDataProvider* provider);

   signals:
    void controllerChanged();
    void providerChanged();
    void hasDataChanged();
    void checkerColorChanged();
    void checkerAlternateColorChanged();
    void terrainOutlineChanged();
    void obliqueGridChanged();
    void obliqueFrameChanged();
    void metricsEnabledChanged();
    void metricsChanged();

   protected:
    void componentComplete() override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

   private:
    void syncViewState(bool settled = false);
    void syncAttachedProvider();
    void queueArrayRegionPiece(int regionX, int regionZ, int dimension, int blocksPerTexel, int layer, const QImage& color,
                               const QImage& surface, bool empty);
    void connectFrameTimings(QQuickWindow* window);
    std::shared_ptr<RenderTimings> timings_{std::make_shared<RenderTimings>()};
    std::shared_ptr<MapRenderState> render_state_{std::make_shared<MapRenderState>()};
    QString timing_text_;
    double frames_per_second_{0.0};
    QList<QMetaObject::Connection> frame_connections_;
    QPointer<QQuickWindow> input_window_;
    /// Repaint this item and the window, again on the next event-loop pass for
    /// a scene graph that is still being created.
    void requestWindowRepaint();
    void refreshMetrics();

    QPointer<MapController> controller_;
    QColor checker_color_{20, 20, 20};
    QColor checker_alternate_color_{40, 40, 40};
    bool terrain_outline_{false};
    QPointer<TerrainDataProvider> provider_;
    MapCameraState camera_;
    /// Last published demand, with its window expressed in region indices.
    TerrainViewportRequest request_;
    bool transparent_void_{false};
    TopDownRenderer top_down_;
    ObliqueRenderer oblique_;
    QRect oblique_selection_;
    QColor oblique_selection_color_;
    QColor oblique_grid_{Qt::transparent};
    bool showing_oblique_{false};
    TileDeliveryQueue tile_delivery_;
    TerrainRenderSettingsSnapshot render_settings_;
    int candidate_blocks_per_texel_{1};
    QTimer lod_settle_timer_;
    /// Incremented whenever the renderer is attached to another world. The
    /// scene-graph thread consumes it once, before sampling anything, so state
    /// owned by the previous session can never reach the new world's atlas.
    std::atomic<quint64> render_reset_generation_{0};
    /// Slices the render thread created after clamping to the device limit;
    /// bounds the level of detail the GUI thread may request.
    std::atomic<int> created_tile_layers_{0};

    bool has_data_{false};
    QTimer metrics_timer_;
    QTimer input_probe_timer_;
    QElapsedTimer input_probe_clock_;
    std::atomic_bool metrics_enabled_{false};
    std::atomic<int> frame_uploaded_tiles_{0};
    std::atomic<int> frame_upload_lod_{1};
    // Written only during scene-graph sync, read by the GUI metrics timer.
    TerrainFrameMetrics published_metrics_;
    TerrainFrameMetrics display_metrics_;
};

#endif
