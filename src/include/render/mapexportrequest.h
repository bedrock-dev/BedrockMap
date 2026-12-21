#pragma once
#include <QElapsedTimer>
#include <QRegion>
#include <QUrl>
#include <algorithm>
#include <atomic>
#include <bit>
#include <limits>
#include <optional>
#include <vector>

#include "render/mapcontent.h"
#include "render/renderstyle.h"

class AsyncLevelLoader;

struct MapExportArea {
    enum class Type { Dimension, Rectangle, Selection, Viewport };
    Type type{Type::Dimension};
    QRect blocks;
    QRegion chunks;
    QRectF projected;

    static constexpr bool validRectangle(int x, int z, int width, int height) {
        constexpr auto limit = std::numeric_limits<int>::max();
        return width > 0 && height > 0 && qint64(x) + width <= limit && qint64(z) + height <= limit;
    }
    static MapExportArea rectangle(QRect bounds);
    static MapExportArea selection(QRegion region);
    static MapExportArea viewport(QPointF centerChunks, QSize viewport, double pixelsPerChunk, TerrainProjection projection);
};

struct MapOutputConfig {
    enum class Format { PNG, XYZ };
    static constexpr int maxPngWidth = (32 * 1024 * 1024) / 4;
    Format format{Format::PNG};
    QUrl destination;
    int pixelsPerChunk{256};
    bool transparent{true};
    int tileSize{1024};
    bool pyramid{true};
    bool leaflet{true};
    static constexpr bool validResolution(int resolution) {
        return resolution >= 2 && resolution <= 512 && std::has_single_bit(unsigned(resolution));
    }
    bool validTileSize() const { return tileSize == 256 || tileSize == 512 || tileSize == 1024 || tileSize == 2048; }
    bool tiled() const { return format == Format::XYZ; }
};

struct MapExecutionConfig {
    int threadCount{8};
    int tileCacheSizeMB{32};
};

struct MapExportEntry {
    QString id;
    MapContent content;
    MapExportArea area;
    std::optional<RenderStyle> style;
};

// A single map after resolving its area and inherited settings.
struct MapExportRequest {
    QString id;
    MapContent content;
    MapOutputConfig output;
    QPointF originBlocks;
    QSize size;
    QRegion selection;
    QRect blockClip;
    QRegion sourceChunks;
    RenderStyle style;
    MapExecutionConfig execution;

    [[nodiscard]] int lod() const { return std::max(1, 16 / output.pixelsPerChunk); }
    [[nodiscard]] QRectF blockRect(const QRect& pixels) const {
        const auto step = 16.0 / output.pixelsPerChunk;
        return {originBlocks + QPointF(pixels.topLeft()) * step, QSizeF(pixels.size()) * step};
    }
};

struct MapExportJob {
    RenderStyle style;
    MapExecutionConfig execution;
    MapOutputConfig output;
    std::vector<MapExportEntry> maps;
    bool forceBatch{false};

    [[nodiscard]] QString validate() const;
    [[nodiscard]] QSize imageSize(const AsyncLevelLoader& loader, const MapExportEntry& entry) const;
    [[nodiscard]] QString prepare(const AsyncLevelLoader& loader, std::vector<MapExportRequest>& requests) const;
};

// Nanoseconds accumulated over the whole job. Bake workers use atomics. Tile writers merge results under a lock.
struct MapExportTimings {
    qint64 open{}, index{}, rendererInit{}, bakeWait{}, drawCommands{}, submitReadback{}, combine{}, encode{}, write{}, encoderWait{},
        tileQueueWait{};
    std::atomic<qint64> rawRead{}, decode{}, load{}, bake{}, chunks{};
};

struct MapExportProgress {
    MapExportTimings* timings{};
    std::atomic_bool canceled{false};
    std::atomic<double> percent{0};
    // Job-wide counters stay monotonic when per-map progress resets.
    std::atomic<qint64> renderedPixels{0}, writtenTiles{0};
    std::atomic_int mapIndex{0}, mapCount{1};
    void report(double localPercent) { percent = std::min(99.99, (100.0 * mapIndex.load() + localPercent) / mapCount.load()); }
    // Read only after the worker has returned successfully.
    QUrl destination;
    QElapsedTimer elapsed;
    MapExportProgress() { elapsed.start(); }
};
