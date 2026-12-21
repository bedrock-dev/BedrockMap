#include "render/mapexportrequest.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>
#include <QtMath>
#include <limits>

#include "loader/asynclevelloader.h"
#include "render/oblique.h"

MapExportArea MapExportArea::rectangle(QRect bounds) {
    MapExportArea a;
    a.type = Type::Rectangle;
    a.blocks = bounds;
    return a;
}
MapExportArea MapExportArea::selection(QRegion region) {
    MapExportArea a;
    a.type = Type::Selection;
    a.chunks = std::move(region);
    return a;
}
MapExportArea MapExportArea::viewport(QPointF centerChunks, QSize viewport, double pixelsPerChunk, TerrainProjection projection) {
    MapExportArea a;
    a.type = Type::Viewport;
    if (!(pixelsPerChunk > 0) || viewport.isEmpty()) return a;
    const QSizeF span = QSizeF(viewport) * (16.0 / pixelsPerChunk);
    QPointF center = centerChunks * 16;
    if (projection == TerrainProjection::Oblique) center = oblique::project(center) * oblique::pixelScale;
    a.projected = {center - QPointF(span.width(), span.height()) / 2, span};
    return a;
}

namespace {
    using Type = MapExportArea::Type;
    QRectF bounds(const AsyncLevelLoader* loader, const MapExportEntry& entry) {
        const auto& area = entry.area;
        const auto& content = entry.content;
        QRectF blocks;
        switch (area.type) {
            case Type::Viewport:
                return area.projected;
            case Type::Rectangle:
                blocks = area.blocks;
                break;
            case Type::Dimension:
            case Type::Selection: {
                QRect chunks = area.chunks.boundingRect();
                if (area.type == Type::Dimension) {
                    if (!loader) return {};
                    const auto box = loader->chunkCoordsBoundingBox(content.dimension);
                    if (!box || !box->valid) return {};
                    chunks = QRect(QPoint(box->min_x, box->min_z), QPoint(box->max_x, box->max_z));
                }
                blocks = {QPointF(chunks.topLeft()) * 16, QSizeF(chunks.size()) * 16};
                break;
            }
        }
        if (blocks.isEmpty()) return {};
        return content.oblique() ? oblique::projection(content.filter, content.layer == MapLayer::Cave).bounds(blocks) : blocks;
    }
    QSize pixels(QRectF rect, int resolution) {
        if (rect.isEmpty() || !MapOutputConfig::validResolution(resolution)) return {};
        const auto size = rect.size() * (resolution / 16.0);
        constexpr double limit = std::numeric_limits<int>::max();
        if (!rect.isValid() || !std::isfinite(rect.x()) || !std::isfinite(rect.y()) || !(size.width() <= limit && size.height() <= limit) ||
            std::abs(rect.left()) > limit / 4 || std::abs(rect.right()) > limit / 4 || std::abs(rect.top()) > limit / 4 ||
            std::abs(rect.bottom()) > limit / 4)
            return {0, 0};
        return {qCeil(size.width()), qCeil(size.height())};
    }
}  // namespace
QSize MapExportJob::imageSize(const AsyncLevelLoader& loader, const MapExportEntry& entry) const {
    return pixels(bounds(&loader, entry), output.pixelsPerChunk);
}

QString MapExportJob::validate() const {
    using Format = MapOutputConfig::Format;
    const auto invalid = QCoreApplication::translate("MapExporter", "Invalid map export size or resolution.");
    if (maps.empty() || output.destination.isEmpty() || !output.destination.isValid() ||
        (output.format != Format::PNG && output.format != Format::XYZ) || execution.threadCount < 1 || execution.tileCacheSizeMB < 1 ||
        (output.tiled() && !output.validTileSize()))
        return QCoreApplication::translate("MapExporter", "Invalid map export settings.");
    if (!MapOutputConfig::validResolution(output.pixelsPerChunk)) return invalid;
    QSet<QString> ids;
    static const QRegularExpression validId(QStringLiteral("^[A-Za-z0-9_-]{1,96}\\z"));
    static const QRegularExpression reserved(QStringLiteral("^(con|prn|aux|nul|com[1-9]|lpt[1-9])$"));
    for (const auto& entry : maps) {
        const QString key = entry.id.toLower();
        if ((forceBatch || maps.size() > 1 || !key.isEmpty()) &&
            (!validId.match(key).hasMatch() || reserved.match(key).hasMatch() || ids.contains(key)))
            return QCoreApplication::translate("MapExporter", "Invalid or duplicate map ID: %1").arg(entry.id);
        ids.insert(key);
        const auto& c = entry.content;
        if (!ChunkCoordsIndex::validDimension(c.dimension) || c.layer < MapLayer::Terrain || c.layer > MapLayer::Cave ||
            (c.projection != TerrainProjection::TopDown && c.projection != TerrainProjection::Oblique))
            return QCoreApplication::translate("MapExporter", "Invalid dimension, layer or projection.");
        if (c.layer != MapLayer::Cave && c.filter.enable_layer_ && (c.filter.layer < oblique::minY || c.filter.layer > oblique::maxY))
            return QCoreApplication::translate("MapExporter", "Invalid block height.");
        if (entry.area.type != Type::Dimension) {
            const auto size = pixels(bounds(nullptr, entry), output.pixelsPerChunk);
            if (size.isEmpty() || (!output.tiled() && size.width() > MapOutputConfig::maxPngWidth)) return invalid;
        }
    }
    return {};
}

QString MapExportJob::prepare(const AsyncLevelLoader& loader, std::vector<MapExportRequest>& requests) const {
    if (auto error = validate(); !error.isEmpty()) return error;
    std::vector<MapExportRequest> prepared;
    for (const auto& entry : maps) {
        MapExportRequest r;
        r.id = entry.id;
        r.content = entry.content;
        auto& c = r.content;
        c.filter.cave_mode_ = c.layer == MapLayer::Cave;
        if (c.filter.cave_mode_) c.filter.enable_layer_ = false;
        const auto rect = bounds(&loader, entry);
        if (rect.isEmpty() && entry.area.type == Type::Dimension)
            return QCoreApplication::translate("MapExporter", "No indexed chunks in dimension %1.").arg(c.dimension);
        r.size = pixels(rect, output.pixelsPerChunk);
        if (r.size.isEmpty() || (!output.tiled() && r.size.width() > MapOutputConfig::maxPngWidth))
            return QCoreApplication::translate("MapExporter", "Invalid map export size or resolution.");
        r.originBlocks = rect.topLeft();
        if (entry.area.type == Type::Selection) r.selection = entry.area.chunks;
        if (entry.area.type == Type::Rectangle && c.oblique()) r.blockClip = entry.area.blocks;
        auto source = c.oblique() ? oblique::projection(c.filter, c.filter.cave_mode_).sourceBounds(rect) : rect;
        if (entry.area.type == Type::Rectangle) source = entry.area.blocks;
        r.sourceChunks = r.selection.isEmpty() ? QRegion(QRectF(source.topLeft() / 16, source.size() / 16).toAlignedRect()) : r.selection;
        if (!r.blockClip.isEmpty()) r.selection = r.sourceChunks;
        r.output = output;
        r.execution = execution;
        r.style = entry.style.value_or(style);
        r.style.normalize();
        prepared.push_back(std::move(r));
    }
    requests = std::move(prepared);
    return {};
}
