#ifndef BEDROCKMAP_MAPOVERLAYQUICKITEM_H
#define BEDROCKMAP_MAPOVERLAYQUICKITEM_H

#include <QtQml/qqmlregistration.h>

#include <QColor>
#include <QLineF>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QRect>
#include <QTimer>
#include <QVector>
#include <memory>

#include "controller/globaldatacontroller.h"
#include "controller/mapcontroller.h"
#include "overlayquadlayer.h"
#include "render/overlay.h"
#include "render/terraindataprovider.h"

class QSGGeometryNode;
class QSGNode;
struct MapRenderState;

struct MapOverlaySelectionSnapshot {
    QVector<QRect> rects;
    QRect dragRect;
    bool importing{false};
    QVector<QLineF> importEdges;
};

struct MapOverlayOpenedChunkSnapshot {
    bool visible{false};
    int chunkX{0};
    int chunkZ{0};
    int dimension{0};
    QColor color;
    qreal borderWidth{0.0};
};

/// Renderer-side overlay layer above the terrain atlas. It publishes the camera
/// actually applied by the terrain node and batches bounds, selection and chunk
/// highlights through reusable quad layers; sprites use their own texture batch.
class MapOverlayQuickItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(MapController* controller READ controller WRITE setController NOTIFY controllerChanged)
    Q_PROPERTY(QObject* cameraSource READ cameraSource WRITE setCameraSource NOTIFY cameraSourceChanged)
    Q_PROPERTY(TerrainDataProvider* provider READ provider WRITE setProvider NOTIFY providerChanged)
    Q_PROPERTY(GlobalDataController* globalData READ globalData WRITE setGlobalData NOTIFY globalDataChanged)
    Q_PROPERTY(QObject* chunkEditor READ chunkEditor WRITE setChunkEditor NOTIFY chunkEditorChanged)
    Q_PROPERTY(bool entitiesVisible READ entitiesVisible WRITE setEntitiesVisible NOTIFY entitiesVisibleChanged)
    Q_PROPERTY(bool playersVisible READ playersVisible WRITE setPlayersVisible NOTIFY playersVisibleChanged)
    Q_PROPERTY(bool portalsVisible READ portalsVisible WRITE setPortalsVisible NOTIFY portalsVisibleChanged)
    Q_PROPERTY(bool slimeChunksVisible READ slimeChunksVisible WRITE setSlimeChunksVisible NOTIFY slimeChunksVisibleChanged)
    Q_PROPERTY(bool villagesVisible READ villagesVisible WRITE setVillagesVisible NOTIFY villagesVisibleChanged)
    Q_PROPERTY(bool hsaVisible READ hsaVisible WRITE setHsaVisible NOTIFY hsaVisibleChanged)
    /// Outline of the chunk coordinate bounds. Requires preloaded chunk coordinates.
    Q_PROPERTY(bool dimensionBorderVisible READ dimensionBorderVisible WRITE setDimensionBorderVisible NOTIFY dimensionBorderVisibleChanged)
    Q_PROPERTY(int actorRenderStyle READ actorRenderStyle WRITE setActorRenderStyle NOTIFY actorRenderStyleChanged)
    Q_PROPERTY(bool gridVisible READ gridVisible WRITE setGridVisible NOTIFY gridVisibleChanged)
    Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY gridColorChanged)
    Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor NOTIFY selectionColorChanged)
    Q_PROPERTY(double viewCenterX READ viewCenterX NOTIFY appliedCameraChanged)
    Q_PROPERTY(double viewCenterZ READ viewCenterZ NOTIFY appliedCameraChanged)
    Q_PROPERTY(double viewScale READ viewScale NOTIFY appliedCameraChanged)

   public:
    explicit MapOverlayQuickItem(QQuickItem* parent = nullptr);

    Q_INVOKABLE QVariantList hitTest(QPointF position) const;
    [[nodiscard]] MapController* controller() const { return controller_; }
    [[nodiscard]] QObject* cameraSource() const { return camera_source_; }
    [[nodiscard]] TerrainDataProvider* provider() const { return provider_; }
    [[nodiscard]] GlobalDataController* globalData() const { return global_data_; }
    [[nodiscard]] QObject* chunkEditor() const { return chunk_editor_; }
    [[nodiscard]] bool entitiesVisible() const { return entities_visible_; }
    [[nodiscard]] bool playersVisible() const { return players_visible_; }
    [[nodiscard]] bool portalsVisible() const { return portals_visible_; }
    [[nodiscard]] bool slimeChunksVisible() const { return slime_chunks_visible_; }
    [[nodiscard]] bool villagesVisible() const { return villages_visible_; }
    [[nodiscard]] bool hsaVisible() const { return hsa_visible_; }
    [[nodiscard]] bool dimensionBorderVisible() const { return dimension_border_visible_; }
    [[nodiscard]] int actorRenderStyle() const { return actor_render_style_; }
    [[nodiscard]] bool gridVisible() const { return grid_visible_; }
    [[nodiscard]] QColor gridColor() const { return grid_color_; }
    [[nodiscard]] QColor selectionColor() const { return selection_color_; }
    [[nodiscard]] double viewCenterX() const { return applied_center_x_; }
    [[nodiscard]] double viewCenterZ() const { return applied_center_z_; }
    [[nodiscard]] double viewScale() const { return applied_scale_; }
    void setController(MapController* controller);
    void setCameraSource(QObject* source);
    void setProvider(TerrainDataProvider* provider);
    void setGlobalData(GlobalDataController* global_data);
    void setChunkEditor(QObject* chunk_editor);
    void setEntitiesVisible(bool visible);
    void setPlayersVisible(bool visible);
    void setPortalsVisible(bool visible);
    void setSlimeChunksVisible(bool visible);
    void setVillagesVisible(bool visible);
    void setHsaVisible(bool visible);
    void setDimensionBorderVisible(bool visible);
    void setActorRenderStyle(int style);
    void setGridVisible(bool visible);
    void setGridColor(const QColor& color);
    void setSelectionColor(const QColor& color);

   signals:
    void controllerChanged();
    void cameraSourceChanged();
    void providerChanged();
    void globalDataChanged();
    void chunkEditorChanged();
    void entitiesVisibleChanged();
    void playersVisibleChanged();
    void portalsVisibleChanged();
    void slimeChunksVisibleChanged();
    void villagesVisibleChanged();
    void hsaVisibleChanged();
    void dimensionBorderVisibleChanged();
    void actorRenderStyleChanged();
    void gridVisibleChanged();
    void gridColorChanged();
    void selectionColorChanged();
    void appliedCameraChanged();

   protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

   private:
    void syncViewState();
    void syncSelectionState();
    void scheduleEntityRefresh();
    void refreshEntities();
    void clearEntities();
    void scheduleSlimeChunkRefresh();
    void refreshSlimeChunks();
    void clearSlimeChunks();
    [[nodiscard]] bool dimensionBorderActive() const;
    [[nodiscard]] bool spritesWanted() const { return entities_visible_ || players_visible_ || portals_visible_; }
    [[nodiscard]] bool rectsWanted() const;
    void scheduleRectRefresh();
    void refreshRects();
    void clearRects();
    void refreshOpenedChunk();
    void updateSlimeChunkNode(QSGNode* root);
    void updateGridNode(QSGNode* root);
    void updateOpenedChunkNode(QSGNode* root, int dimension);

    // Built during scene graph synchronization while the GUI thread is blocked.
    // Retain the immutable batches for the lifetime of the hit targets.
    struct HitTarget {
        QRectF bounds;
        const ActorSprite* actor;
        const OverlayRect* rect;
    };
    std::shared_ptr<const QVector<ActorSprite>> displayed_sprites_;
    std::shared_ptr<const QVector<OverlayRect>> displayed_rects_;
    QVector<HitTarget> hits_;
    QPointer<MapController> controller_;
    QPointer<QObject> camera_source_;
    QPointer<TerrainDataProvider> provider_;
    QPointer<GlobalDataController> global_data_;
    QPointer<QObject> chunk_editor_;
    std::shared_ptr<MapRenderState> camera_state_;
    QTimer entity_refresh_timer_;
    bool entities_visible_{true};
    bool players_visible_{false};
    bool portals_visible_{false};
    QTimer slime_chunk_refresh_timer_;
    bool slime_chunks_visible_{false};
    bool villages_visible_{false};
    bool hsa_visible_{false};
    bool dimension_border_visible_{false};
    int actor_render_style_{0};
    bool grid_visible_{true};
    QColor grid_color_{QStringLiteral("#bbbbbb")};
    QColor selection_color_{218, 255, 251, 80};
    mutable QMutex entities_mutex_;
    std::shared_ptr<const QVector<ActorSprite>> entity_sprites_;
    QSGGeometryNode* sprite_node_{nullptr};
    int sprite_vertex_capacity_{0};
    mutable QMutex slime_chunks_mutex_;
    std::shared_ptr<const QVector<QRect>> slime_chunks_;
    OverlayQuadLayer slime_layer_;
    QTimer rect_refresh_timer_;
    mutable QMutex rects_mutex_;
    std::shared_ptr<const QVector<OverlayRect>> overlay_rects_;
    mutable QMutex selection_mutex_;
    std::shared_ptr<const MapOverlaySelectionSnapshot> selection_snapshot_;
    OverlayQuadLayer rect_layer_;
    QSGGeometryNode* grid_node_{nullptr};
    int grid_vertex_capacity_{0};
    OverlayQuadLayer selection_layer_;
    mutable QMutex opened_chunk_mutex_;
    MapOverlayOpenedChunkSnapshot opened_chunk_;
    OverlayQuadLayer opened_chunk_layer_;
    qreal center_x_{0.0};
    qreal center_z_{0.0};
    qreal scale_{64.0};
    double applied_center_x_{0.0};
    double applied_center_z_{0.0};
    double applied_scale_{64.0};
    quint64 published_camera_revision_{0};
};

#endif  // BEDROCKMAP_MAPOVERLAYQUICKITEM_H
