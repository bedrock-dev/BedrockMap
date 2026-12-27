#pragma once
#include <array>
#include <optional>

#include "terrainframe.h"
#include "terrainmaterial.h"

class QQuickWindow;
class QSGGeometryNode;
class QSGNode;

/// Scene-graph objects reset together. Qt owns the material and textures through
/// the geometry node, so these pointers must remain non-owning.
struct ArrayGpuResources {
    QSGGeometryNode* node{nullptr};
    TerrainArrayMaterial* material{nullptr};
    TerrainAtlasTexture* color{nullptr};
    TerrainAtlasTexture* surface{nullptr};
    TerrainAtlasTexture* pageTable{nullptr};
    TerrainAtlasTexture* overview{nullptr};
    QImage biomePalette;

    void resetPointers() {
        node = nullptr;
        material = nullptr;
        color = surface = pageTable = overview = nullptr;
    }
};

/// Render-thread tile residency and page-table bookkeeping.
struct ArrayTilePool {
    QRect overviewChunks;
    qint64 overviewCacheKey{0};
    QHash<TerrainWorldTileKey, int> tileLayers;
    QVector<quint64> layerLastUsed;
    QHash<int, quint64> retiringLayers;
    QVector<int> freeLayers;
    std::array<QImage, terrain_render_config::page_table_levels> pageTableImages;
    // Separate quadrants keep wrapped updates near coordinate zero small.
    std::array<std::array<QRect, 4>, terrain_render_config::page_table_levels> dirtyPages{};
    bool resetPages{true};
    void moveWindow(const QRect& window);
    void setPage(const TerrainWorldTileKey& key, std::optional<int> mapping);
    void clearPage(const TerrainWorldTileKey& key);
    void uploadPages(TerrainAtlasTexture& texture);
    QRect pageTableWindow;
    int activeDimension{-1};
    int activeLayer{-1};
    /// Slices in the current color/surface arrays.
    int layerCount{0};
    quint64 frameCounter{0};
    QSizeF geometrySize;
    bool layersExhaustedLogged{false};

    void invalidate(const QRegion& stale, QVector<TerrainAtlasUpload>& colors, QVector<TerrainAtlasUpload>& surfaces);
    void resetOverview() {
        overviewChunks = {};
        overviewCacheKey = 0;
    }

    void resetForViewChange(int dimension, int layer) {
        resetOverview();
        activeDimension = dimension;
        activeLayer = layer;
        tileLayers.clear();
        pageTableWindow = {};
        retiringLayers.clear();
        resetPages = true;
        layersExhaustedLogged = false;
        layerLastUsed.fill(0, layerCount);
        freeLayers.resize(layerCount);
        for (int i = 0; i < layerCount; ++i) freeLayers[i] = i;
    }
};

struct TopDownResult {
    int createdLayers{};
    bool redeliver{};
    bool repaint{};
    bool rendered{};
    TerrainFrameMetrics metrics;
};

class TopDownRenderer {
   public:
    QSGNode* render(QSGNode* oldNode, const TerrainFrameState& frame, TopDownResult& result);
    void reset() { array_gpu_.resetPointers(); }

   private:
    bool createTerrainTextures(QRhi* rhi, QSGNode* root, int layers, TerrainLighting lighting);
    ArrayGpuResources array_gpu_;
    ArrayTilePool array_tile_pool_;
    quint64 applied_render_reset_generation_{};
    int allocation_limit_{};
#ifdef Q_OS_ANDROID
    int previousLevel_{-1};
#endif
    bool allocation_failed_{};
};
