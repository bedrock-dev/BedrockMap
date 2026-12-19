#pragma once
#include <QColor>
#include <QHash>
#include <QImage>
#include <QRegion>
#include <algorithm>
#include <deque>
#include <memory>
#include <utility>

#include "model/mapviewstate.h"
#include "render/gpurenderoptions.h"
#include "render/rendertimings.h"
#include "render/terraintiles.h"

/// Floor division, so region indices stay correct west/north of the origin.
inline int terrainFloorDiv(int value, int divisor) {
    const int quotient = value / divisor;
    return (value % divisor < 0) ? quotient - 1 : quotient;
}

inline int shadowReachBlocks(const GpuRenderOptions& gpu) {
    return gpu.shadow_enabled && gpu.shadow_strength > 0.0f ? gpu.shadow_steps : 0;
}

struct TerrainRenderSettingsSnapshot {
    GpuRenderOptions gpu;
    int cpuShadowLevel{150};
    bool highDetailMap{false};
    /// Requested tile-array slices; the render thread clamps to the device limit.
    [[nodiscard]] int tileLayers() const {
        return highDetailMap ? terrain_render_config::high_detail_tile_array_layers : terrain_render_config::tile_array_layers;
    }
};

class QQuickWindow;
struct TileDeliveryQueue;

// Borrows item state only during Qt Quick's synchronized updatePaintNode call.
struct TerrainFrameState {
    const MapCameraState& camera;
    const TerrainViewportRequest& request;
    const TerrainRenderSettingsSnapshot& settings;
    bool transparentVoid;
    QQuickWindow* window;
    QSizeF size;
    TileDeliveryQueue& delivery;
    quint64 generation;
    QColor checker;
    QColor alternate;
    bool outline;
    std::shared_ptr<RenderTimings> timings;
};

struct TerrainWorldTileKey {
    int lod{1};
    int x{0};
    int z{0};
    int dimension{0};
    int layer{0};
    bool operator==(const TerrainWorldTileKey& other) const {
        return lod == other.lod && x == other.x && z == other.z && dimension == other.dimension && layer == other.layer;
    }
};
struct TerrainWorldTileReady {
    TerrainWorldTileKey key;
    QImage color;
    QImage surface;
    QPoint destination;
    bool empty{false};
    [[nodiscard]] QPoint regionIndex() const {
        const int pixels = terrain_render_config::region_blocks / key.lod;
        return QPoint(key.x * key.lod + destination.x() / pixels, key.z * key.lod + destination.y() / pixels);
    }
};

struct TerrainFrameMetrics {
    int terrainSlots{0};
    int loadingSlots{0};
    int emptySlots{0};
    int blocksPerTexel{1};
    int atlasSlotsPerSide{0};
    int uploadedTiles{0};
    int uploadCommands{0};
    qint64 uploadBytes{0};
    double uploadPrepMs{0.0};
};

inline std::size_t qHash(const TerrainWorldTileKey& key, std::size_t seed = 0) noexcept {
    std::size_t value = static_cast<std::size_t>(static_cast<std::uint32_t>(key.lod));
    value = value * 1315423911u + static_cast<std::uint32_t>(key.x);
    value = value * 1315423911u + static_cast<std::uint32_t>(key.z);
    value = value * 1315423911u + static_cast<std::uint32_t>(key.dimension);
    value = value * 1315423911u + static_cast<std::uint32_t>(key.layer);
    return value ^ seed;
}

struct TerrainOverviewSnapshot {
    QImage image;
    QRect chunks;
    int dimension{-1};
};

/// The GUI owns deliveries. Renderers consume them only during updatePaintNode,
/// while Qt Quick blocks the GUI thread. No references survive synchronization.
struct TileDeliveryQueue {
   private:
    // One payload per canonical region, even when several share a packed layer.
    QHash<QPoint, TerrainWorldTileReady> pending;
    std::deque<QPoint> order;
    QRect priorityWindow;
    bool needsPriority{false};
    QHash<int, QRegion> invalidated;
    bool resetResidency{false};
    QImage overview;
    QRect overviewChunks;
    int overviewDimension{-1};

   public:
    void clear() {
        pending.clear();
        order.clear();
        invalidated.clear();
        resetResidency = true;
        overview = {};
        overviewChunks = {};
        overviewDimension = -1;
    }

    void invalidate(const QRegion& chunks, int dimension) {
        invalidated[dimension] += chunks;
        std::erase_if(order, [&](const QPoint& pos) {
            if (!chunks.intersects(QRect(pos * constant::RW, QSize(constant::RW, constant::RW)))) return false;
            if (pending.constFind(pos)->key.dimension != dimension) return false;
            pending.remove(pos);
            return true;
        });
        if (overviewDimension == dimension) overview = {};
    }

    void changeRequest(const TerrainViewportRequest& previous, const TerrainViewportRequest& next) {
        if (previous == next) return;
        if (!previous.canReuseWith(next)) {
            pending.clear();
            order.clear();
            return;
        }
        std::erase_if(order, [&](const QPoint& pos) {
            if (next.regions.contains(pos)) return false;
            pending.remove(pos);
            return true;
        });
    }

    void pushTile(TerrainWorldTileReady tile) {
        const auto pos = tile.regionIndex();
        if (!pending.contains(pos)) {
            order.push_back(pos);
            needsPriority = true;
        }
        pending.insert(pos, std::move(tile));
    }

    void beginSync(int dimension, QRegion& stale, bool& reset) {
        stale = invalidated.value(dimension);
        invalidated.clear();
        reset = std::exchange(resetResidency, false);
    }

    void prioritize(const QRect& visible) {
        if (!needsPriority && priorityWindow == visible) return;
        priorityWindow = visible;
        needsPriority = false;
        // Preserve provider order within the viewport and the shading margin.
        const auto onScreen = [&](const QPoint& pos) { return visible.contains(pos); };
        if (!std::is_partitioned(order.begin(), order.end(), onScreen)) std::stable_partition(order.begin(), order.end(), onScreen);
    }

    [[nodiscard]] bool empty() const { return order.empty(); }
    [[nodiscard]] size_t size() const { return order.size(); }
    [[nodiscard]] const TerrainWorldTileReady& front() const { return *pending.constFind(order.front()); }
    TerrainWorldTileReady pop() {
        const auto pos = order.front();
        order.pop_front();
        auto tile = pending.take(pos);
        // Release peak hash storage after a large refill, keeping small batches cheap.
        if (order.empty() && pending.capacity() > 128) pending.clear();
        return tile;
    }

    void defer() {
        const auto pos = order.front();
        order.pop_front();
        order.push_back(pos);
    }

    void setOverview(QImage image, const QRect& chunks, int dimension) {
        overview = std::move(image);
        overviewChunks = chunks;
        overviewDimension = dimension;
    }

    [[nodiscard]] TerrainOverviewSnapshot overviewSnapshot() const { return {overview, overviewChunks, overviewDimension}; }
};

// GUI-thread policy. The selected request is borrowed during scene-graph sync.
struct TerrainViewport {
    const MapCameraState& camera;
    QSizeF size;
    const TerrainRenderSettingsSnapshot& settings;
    int layers;
    bool overviewAvailable;

    [[nodiscard]] int blocksPerTexelFor() const;
    [[nodiscard]] TerrainViewportRequest request(int level) const;

   private:
    [[nodiscard]] QRect regionWindow(int level) const;
};
