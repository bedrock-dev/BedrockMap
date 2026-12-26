#include "render/terraindataprovider.h"

#include <QElapsedTimer>
#include <QSet>
#include <QThread>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <tuple>

#include "base/platform.h"
#include "base/resourcemanager.h"
#include "loader/asynclevelloader.h"
#include "render/terraintiles.h"

namespace {
    /// Delay between budgeted passes of a visible-window scan. A scan only requests
    /// bakes and submits tile builds; it never samples pixels on the GUI thread.
    constexpr int poll_interval_ms = 16;
    constexpr qint64 poll_budget_ns = 6'000'000;

    int floorDiv(int value, int divisor) {
        const int quotient = value / divisor;
        return (value % divisor < 0) ? quotient - 1 : quotient;
    }

    QPoint regionIndexAt(QPoint chunkOrigin) {
        return QPoint(floorDiv(chunkOrigin.x(), constant::RW), floorDiv(chunkOrigin.y(), constant::RW));
    }

    bool fullTileRefresh() {
        static const bool enabled = !qEnvironmentVariable("BEDROCKMAP_FULL_TILE_REFRESH").isEmpty();
        return enabled;
    }

}  // namespace

TerrainDataProvider::TerrainDataProvider(const ResourceManager& resources, const setting::Settings& settings, QObject* parent)
    : QObject(parent), resources_(resources), settings_(settings) {
    overview_pool_.setMaxThreadCount(1);
    const int cache_megabytes = std::clamp(settings_.gpuTileSnapshotCacheSizeMB, 8, 512);
    snapshot_budget_ = static_cast<qsizetype>(cache_megabytes) * 1024 * 1024;
    snapshot_cache_.setMaxCost(snapshot_budget_);
    connect(&overview_watcher_, &QFutureWatcher<QImage>::finished, this, [this] {
        if (!active_ || !viewportRequest_.overview) {
            if (overview_watcher_.future().resultCount()) overview_watcher_.setFuture({});
            return;
        }
        if (viewportRequest_.overview) schedulePoll();
    });
    poll_timer_.setSingleShot(true);
    poll_timer_.setInterval(poll_interval_ms);
    connect(&poll_timer_, &QTimer::timeout, this, &TerrainDataProvider::poll);
    prefetch_timer_.setInterval(16);
    connect(&prefetch_timer_, &QTimer::timeout, this, &TerrainDataProvider::processPrefetchChunk);
    // Sampling is much lighter than a region bake and should not compete with
    // the loader's LevelDB workers or saturate the machine while zooming out.
    tile_pool_.setMaxThreadCount(std::clamp(QThread::idealThreadCount() / 4, 1, 3));
}

TerrainDataProvider::~TerrainDataProvider() { waitForBackgroundTasks(); }

void TerrainDataProvider::waitForBackgroundTasks() {
    overview_pool_.waitForDone();
    tile_pool_.waitForDone();
}

bool TerrainDataProvider::overviewEnabled() const {
    return loader_ && settings_.preloadAllChunkCoords && settings_.chunkOverviewEnabled && loader_->chunkOverviewEnabled();
}

bool TerrainDataProvider::chunkCoordsEnabled() const { return loader_ && loader_->preloadAllChunkCoords(); }

QRect TerrainDataProvider::chunkCoordsBounds(int dimension) const {
    if (!loader_) return {};
    const auto bounds = loader_->chunkCoordsBoundingBox(dimension);
    if (!bounds || !bounds->valid) return {};
    return QRect(QPoint(bounds->min_x, bounds->min_z), QPoint(bounds->max_x, bounds->max_z));
}

void TerrainDataProvider::buildOverview() {
    if (!overviewEnabled() || !loader_->chunkCoordsReady() || overview_watcher_.isRunning()) return;
    const QRect chunks(viewportRequest_.regions.x() * constant::RW, viewportRequest_.regions.y() * constant::RW,
                       viewportRequest_.regions.width() * constant::RW, viewportRequest_.regions.height() * constant::RW);
    // Reuse the completed image for a replacement consumer. Compare the
    // unpadded extent so a narrow viewport cannot trigger endless rebuilds.
    constexpr int padding = 2 * constant::COORDS_REGION_SIZE;
    if (overview_world_ == world_generation_ && overview_dimension_ == viewportRequest_.dimension &&
        overview_revision_ == loader_->chunkCoords().overviewRevision() && overview_window_.contains(chunks) &&
        overview_window_.width() - padding <= chunks.width() * 1.5 && overview_window_.height() - padding <= chunks.height() * 1.5 &&
        overview_watcher_.future().resultCount() > 0) {
        if (!overview_delivered_) {
            overview_delivered_ = true;
            emit overviewReady(overview_watcher_.result(), overview_window_, overview_dimension_);
        }
        return;
    }
    overview_window_ = chunks.adjusted(-constant::COORDS_REGION_SIZE, -constant::COORDS_REGION_SIZE, constant::COORDS_REGION_SIZE,
                                       constant::COORDS_REGION_SIZE);
    overview_dimension_ = viewportRequest_.dimension;
    overview_world_ = world_generation_;
    overview_revision_ = loader_->chunkCoords().overviewRevision();
    overview_delivered_ = false;
    const auto* index = &loader_->chunkCoords();
    overview_watcher_.setFuture(QtConcurrent::run(&overview_pool_, [index, chunks = overview_window_, dim = overview_dimension_] {
        constexpr int side = terrain_render_config::overview_texture_pixels;
        return index->overviewImage(dim, chunks, QSize(side, side));
    }));
}

QStringList TerrainDataProvider::loaderDebug() const {
    QStringList lines;
    const quint64 snapshot_lookups = snapshot_hits_ + snapshot_misses_;
    const double snapshot_rate =
        snapshot_lookups ? 100.0 * static_cast<double>(snapshot_hits_) / static_cast<double>(snapshot_lookups) : 0.0;
    const double average_kib =
        snapshot_inserts_ ? static_cast<double>(snapshot_bytes_) / static_cast<double>(snapshot_inserts_) / 1024.0 : 0.0;
    lines.emplace_back(QStringLiteral("Tile stream:"));
    lines.emplace_back(QStringLiteral(" - snapshot cache: %1 entries, %2/%3 MiB, hit %4/%5 (%6%)")
                           .arg(snapshot_cache_.size())
                           .arg(snapshot_cache_.totalCost() / (1024.0 * 1024.0), 0, 'f', 1)
                           .arg(snapshot_cache_.maxCost() / (1024.0 * 1024.0), 0, 'f', 1)
                           .arg(snapshot_hits_)
                           .arg(snapshot_lookups)
                           .arg(snapshot_rate, 0, 'f', 1));
    lines.emplace_back(QStringLiteral(" - built tiles: %1, average %2 KiB, retries %3, rejected tasks %4")
                           .arg(snapshot_inserts_)
                           .arg(average_kib, 0, 'f', 1)
                           .arg(retries_)
                           .arg(stale_tile_tasks_));
    lines.emplace_back(QStringLiteral(" - demand: window %1, pending %2, empty %3, scan queue %4")
                           .arg(window_regions_)
                           .arg(pendingRegions())
                           .arg(empty_regions_)
                           .arg(scan_queue_.size()));
    lines.emplace_back(QStringLiteral(" - %1 ranges, %2 sampling leases (~%3 MiB base, may overlap cache)")
                           .arg(scan_ranges_.size())
                           .arg(in_flight_.size())
                           .arg(in_flight_.size() * sizeof(ChunkRegion) / 1048576.0, 0, 'f', 1));
    lines.emplace_back(QStringLiteral(" - delivery: %1 tiles, last scan %2 ms").arg(delivered_tiles_).arg(poll_time_ms_, 0, 'f', 2));
    if (!loader_) return lines;
    lines.emplace_back(QStringLiteral("Loader:"));
    for (const auto& line : loader_->debugInfo()) lines.append(line);
    return lines;
}

double TerrainDataProvider::memoryUsageMiB() const { return platform::memoryUsageMiB(); }

int TerrainDataProvider::regionCacheCount() const { return loader_ ? loader_->regionCacheCount() : 0; }
int TerrainDataProvider::emptyRegionCount() const { return loader_ ? loader_->emptyRegionCount() : 0; }
int TerrainDataProvider::pendingBakes() const { return loader_ ? loader_->pendingBakeCount() : 0; }
int TerrainDataProvider::activeBakes() const { return loader_ ? loader_->activeBakeCount() : 0; }

void TerrainDataProvider::setLoader(AsyncLevelLoader* loader) {
    if (loader_ == loader) return;
    overview_pool_.waitForDone();
    overview_watcher_.setFuture({});
    overview_delivered_ = false;
    emit overviewReady({}, {}, -1);
    ++world_generation_;
    if (loader_) {
        loader_->setTimings({});
        disconnect(loader_, nullptr, this, nullptr);
    }
    loader_ = loader;
    snapshot_cache_.clear();
    emit tilesReset();
    resetDelivery();
    if (!loader_) {
        poll_timer_.stop();
        emit chunkCoordsBoundsChanged();
        return;
    }
    loader_->setTimings(timings_);
    loader_->setRenderActive(active_ && !viewportRequest_.overview);
    syncLoaderTileRequest();
    // Both objects live on the owner thread. Consume the validated result
    // before another edit or an LRU eviction can intervene.
    connect(loader_, &AsyncLevelLoader::regionBaked, this, &TerrainDataProvider::onRegionReady);
    connect(loader_, &AsyncLevelLoader::chunkCoordsPreloadFinished, this, &TerrainDataProvider::chunkCoordsBoundsChanged,
            Qt::QueuedConnection);
    connect(loader_, &AsyncLevelLoader::dirtyChanged, this, &TerrainDataProvider::chunkCoordsBoundsChanged, Qt::QueuedConnection);
    connect(loader_, &AsyncLevelLoader::chunkCoordsPreloadFinished, this, [this] { schedulePoll(); });
    redeliver();
}

void TerrainDataProvider::setTimings(const std::shared_ptr<RenderTimings>& timings) {
    timings_ = timings;
    if (loader_) loader_->setTimings(timings_);
}

void TerrainDataProvider::setActive(bool active) {
    if (active_ == active) return;
    active_ = active;
    snapshot_cache_.setMaxCost(active ? snapshot_budget_ : std::min<qsizetype>(snapshot_budget_ / 4, 8 * 1024 * 1024));
    if (!active_) {
        setTimings({});
        if (!overview_watcher_.isRunning()) overview_watcher_.setFuture({});
        resetDelivery();
        if (loader_) {
            loader_->setRenderActive(false);
            syncLoaderTileRequest();
        }
        return;
    }
    if (!loader_) return;
    loader_->setRenderActive(!viewportRequest_.overview);
    redeliver();
}

void TerrainDataProvider::schedulePoll(int delay_ms) {
    if (!active_ || !loader_ || !loader_->isOpen() || !viewportRequest_.regions.isValid()) {
        poll_timer_.stop();
        return;
    }
    if (!poll_timer_.isActive() || poll_timer_.remainingTime() > delay_ms) poll_timer_.start(delay_ms);
}

void TerrainDataProvider::resetDelivery() {
    catch_up_ = false;
    prefetch_timer_.stop();
    failures_.clear();
    poll_timer_.stop();
    tile_pool_.clear();
    delivered_.clear();
    pending_bakes_.clear();
    in_flight_.clear();
    delivered_tiles_ = 0;
    empty_regions_ = 0;
    resetScan();
}

void TerrainDataProvider::setViewport(TerrainViewportRequest request) {
    request.overview = request.overview && overviewEnabled();
    request.blocksPerTexel = request.overview ? terrain_render_config::overview_blocks_per_texel : std::max(1, request.blocksPerTexel);
    const TerrainViewportRequest old = viewportRequest_;
    if (old == request) {
        if (catch_up_) schedulePoll();
        return;
    }
    viewportRequest_ = request;
    window_regions_ =
        static_cast<int>(std::min<qint64>(std::numeric_limits<int>::max(), qint64(request.regions.width()) * request.regions.height()));
    if (old.overview != request.overview) {
        overview_delivered_ = false;
        if (!request.overview) {
            emit overviewReady({}, {}, -1);
            if (!overview_watcher_.isRunning()) overview_watcher_.setFuture({});
        }
        if (loader_ && active_) loader_->setRenderActive(!request.overview);
    }
    if (request.overview) {
        if (!old.overview) {
            resetDelivery();
            syncLoaderTileRequest();
        } else {
            resetScan();
        }
        schedulePoll();
        return;
    }

    if (!old.canReuseWith(request)) {
        resetDelivery();
        rebuildFullScan();
    } else {
        // Keep the unresolved overlap and append only regions introduced by
        // the new edges.
        std::deque<region_pos> retained;
        for (const auto& pos : scan_queue_) {
            if (regionInWindow(pos)) retained.push_back(pos);
        }
        scan_queue_ = std::move(retained);
        for (auto& range : scan_ranges_) range.area &= request.regions;
        std::erase_if(scan_ranges_, [](const ScanRange& range) { return range.area.isEmpty(); });
        scan_complete_ = false;

        const auto outside = [this](const TerrainTileKey& key) { return !regionInWindow({key.regionX, key.regionZ, key.dimension}); };
        std::erase_if(pending_bakes_, outside);
        std::erase_if(failures_, [&](const auto& entry) { return outside(entry.first); });

        const QRect& oldRegions = old.regions;
        const QRect& newRegions = request.regions;
        if (oldRegions.left() > newRegions.left())
            appendScanRange(newRegions.left(), newRegions.top(), std::min(newRegions.right(), oldRegions.left() - 1), newRegions.bottom());
        if (oldRegions.right() < newRegions.right())
            appendScanRange(std::max(newRegions.left(), oldRegions.right() + 1), newRegions.top(), newRegions.right(), newRegions.bottom());
        const int overlapLeft = std::max(newRegions.left(), oldRegions.left());
        const int overlapRight = std::min(newRegions.right(), oldRegions.right());
        if (oldRegions.top() > newRegions.top())
            appendScanRange(overlapLeft, newRegions.top(), overlapRight, std::min(newRegions.bottom(), oldRegions.top() - 1));
        if (oldRegions.bottom() < newRegions.bottom())
            appendScanRange(overlapLeft, std::max(newRegions.top(), oldRegions.bottom() + 1), overlapRight, newRegions.bottom());

        std::erase_if(delivered_, [&](const auto& entry) {
            if (!outside(entry.first)) return false;
            if (entry.second.empty) --empty_regions_;
            return true;
        });
    }
    // Overlap changes keep the existing scan but still require a fresh
    // completion notification for the new viewport.
    requestCatchUp();
    syncLoaderTileRequest();
    if (loader_ && active_ && request.regions.isValid()) {
        loader_->setRenderViewport({request.regions.left() * constant::RW, request.regions.top() * constant::RW, request.dimension},
                                   {request.regions.right() * constant::RW, request.regions.bottom() * constant::RW, request.dimension});
    }
    schedulePoll();
}

void TerrainDataProvider::redeliver() {
    resetDelivery();
    overview_delivered_ = false;
    requestCatchUp();
    rebuildFullScan();
    syncLoaderTileRequest();
    // Deferred, so the renderer publishes its new state before tiles arrive.
    schedulePoll();
}

void TerrainDataProvider::reload() {
    if (!loader_) return;
    snapshot_cache_.clear();
    emit tilesReset();
    redeliver();
}

void TerrainDataProvider::prefetchCoarserLevels(int max_levels) {
    if (viewportRequest_.projection == TerrainProjection::Oblique || viewportRequest_.overview || max_levels <= 0 || !active_ || !loader_ ||
        !loader_->isOpen() || !viewportRequest_.regions.isValid())
        return;
    if (catch_up_ || prefetch_timer_.isActive() || viewportRequest_.blocksPerTexel >= terrain_render_config::max_blocks_per_texel) return;
    prefetch_regions_ = viewportRequest_.regions;
    prefetch_region_x_ = prefetch_regions_.left();
    prefetch_region_z_ = prefetch_regions_.top();
    prefetch_levels_ = std::min(max_levels, terrain_render_config::page_table_levels);
    prefetch_timer_.start();
}

void TerrainDataProvider::processPrefetchChunk() {
    if (catch_up_ || viewportRequest_.overview || !active_ || !loader_ || !loader_->isOpen() ||
        prefetch_regions_ != viewportRequest_.regions) {
        prefetch_timer_.stop();
        return;
    }
    constexpr int max_visits_per_chunk = 32;
    const int layer = viewportRequest_.layer;
    int visits = 0;
    while (prefetch_region_z_ <= prefetch_regions_.bottom() && visits < max_visits_per_chunk) {
        if (in_flight_.size() + prefetch_levels_ > terrain_render_config::max_tile_samples) return;
        const region_pos pos{prefetch_region_x_ * constant::RW, prefetch_region_z_ * constant::RW, viewportRequest_.dimension};
        const int lastLevel = std::min(terrain_render_config::max_blocks_per_texel, viewportRequest_.blocksPerTexel << prefetch_levels_);
        ++visits;
        // Prefetch must not initiate a new LevelDB bake.
        const auto lease = loader_->regionLease(pos);
        if (lease) {
            for (int level = viewportRequest_.blocksPerTexel * 2; level <= lastLevel; level *= 2) {
                const TerrainTileKey key{pos.x, pos.z, pos.dim, level, layer};
                if (!snapshot_cache_.contains(key)) sampleTile(key, lease);
            }
        }
        if (++prefetch_region_x_ > prefetch_regions_.right()) {
            prefetch_region_x_ = prefetch_regions_.left();
            ++prefetch_region_z_;
        }
    }
    if (prefetch_region_z_ > prefetch_regions_.bottom()) prefetch_timer_.stop();
}

QVector<ActorSprite> TerrainDataProvider::actorSprites(const ChunkArea& area, int render_style, int max_sprites) {
    QVector<ActorSprite> result;
    if (!active_ || !loader_ || !loader_->isOpen() || !area.valid() || max_sprites <= 0) return result;
    const int region_x0 = floorDiv(area.minChunkX, constant::RW) * constant::RW;
    const int region_z0 = floorDiv(area.minChunkZ, constant::RW) * constant::RW;
    const int region_x1 = floorDiv(area.maxChunkX, constant::RW) * constant::RW;
    const int region_z1 = floorDiv(area.maxChunkZ, constant::RW) * constant::RW;
    for (int z = region_z0; z <= region_z1; z += constant::RW) {
        for (int x = region_x0; x <= region_x1; x += constant::RW) {
            const region_pos pos{x, z, area.dimension};
            const ChunkRegion* region = nullptr;
            if (loader_->regionState(pos, &region) != AsyncLevelLoader::RegionState::Ready) continue;
            for (const auto& [chunk, types] : region->actors_) {
                for (const auto& [type, positions] : types) {
                    const auto* icon = resources_.actorImage(type);
                    if (!icon || positions.empty()) continue;
                    if (render_style == 0) {
                        for (const auto& actor : positions) {
                            result.append(ActorSprite{icon,
                                                      actor.position.x,
                                                      actor.position.z,
                                                      1.0f,
                                                      type,
                                                      actor.uid,
                                                      {chunk.x, chunk.z},
                                                      actor.position.y,
                                                      chunk.dim});
                            if (result.size() >= max_sprites) return result;
                        }
                    } else {
                        const auto& actor = positions.back().position;
                        result.append(ActorSprite{icon, actor.x, actor.z, static_cast<float>(std::log2(positions.size() + 1))});
                        if (result.size() >= max_sprites) return result;
                    }
                }
            }
        }
    }
    return result;
}

QVector<OverlayRect> TerrainDataProvider::hsaRects(const ChunkArea& area) {
    QVector<OverlayRect> result;
    if (viewportRequest_.overview) return result;
    if (!active_ || !loader_ || !loader_->isOpen() || !area.valid()) return result;
    const auto colorFor = [](bl::HSAType type) -> QColor {
        switch (type) {
            case bl::NetherFortress:
                return QColor(0, 223, 162, 255);
            case bl::SwampHut:
                return QColor(255, 0, 96, 255);
            case bl::OceanMonument:
                return QColor(246, 250, 112, 255);
            case bl::PillagerOutpost:
                return QColor(0, 121, 255, 255);
            case bl::Unknown:
                return QColor(0, 0, 0, 0);
        }
        return QColor(0, 0, 0, 0);
    };
    const int region_x0 = floorDiv(area.minChunkX, constant::RW) * constant::RW;
    const int region_z0 = floorDiv(area.minChunkZ, constant::RW) * constant::RW;
    const int region_x1 = floorDiv(area.maxChunkX, constant::RW) * constant::RW;
    const int region_z1 = floorDiv(area.maxChunkZ, constant::RW) * constant::RW;
    // Every chunk stores the structure pieces that touch it, so one piece is
    // repeated in each chunk and region it spans. Draw each piece once.
    std::map<std::tuple<int, int, int, int, int>, qsizetype> seen;
    for (const auto& [key, delivery] : delivered_) {
        if (key.dimension != area.dimension || key.regionX < region_x0 || key.regionX > region_x1 || key.regionZ < region_z0 ||
            key.regionZ > region_z1)
            continue;
        for (const auto& piece : delivery.areas) {
            const auto& hsa = piece.area;
            QColor outline = colorFor(hsa.type);
            if (outline.alpha() == 0) continue;
            const auto key2d = std::make_tuple(int(hsa.type), hsa.min_pos.x, hsa.min_pos.z, hsa.max_pos.x, hsa.max_pos.z);
            const auto [existing, inserted] = seen.emplace(key2d, result.size());
            if (!inserted) {
                result[existing->second].hsaChunks.append(piece.chunk);
                continue;
            }
            QColor fill = outline;
            fill.setAlpha(100);
            result.push_back(OverlayRect{static_cast<float>(hsa.min_pos.x),
                                         static_cast<float>(hsa.min_pos.z),
                                         static_cast<float>(hsa.max_pos.x + 1),
                                         static_cast<float>(hsa.max_pos.z + 1),
                                         area.dimension,
                                         outline,
                                         fill,
                                         {},
                                         int(hsa.type),
                                         {piece.chunk}});
        }
    }
    return result;
}

QImage TerrainDataProvider::slimeChunkImage(const region_pos& pos) {
    if (!active_ || !loader_ || !loader_->isOpen() || pos.dim != 0) return {};
    return loader_->bakedSlimeChunkImage(pos);
}

void TerrainDataProvider::clear() {
    overview_delivered_ = false;
    resetDelivery();
    snapshot_cache_.clear();
    emit tilesReset();
    emit overviewReady({}, {}, -1);
    viewportRequest_ = {};
}

void TerrainDataProvider::invalidateRegions(const QRegion& chunkRegion, int dimension) {
    if (chunkRegion.isEmpty()) return;
    const auto affected = [&](const TerrainTileKey& key) {
        return key.dimension == dimension && chunkRegion.intersects(QRect(key.regionX, key.regionZ, constant::RW, constant::RW));
    };
    for (const auto& key : snapshot_cache_.keys())
        if (affected(key)) snapshot_cache_.remove(key);
    std::erase_if(in_flight_, [&](const auto& entry) { return affected(entry.first); });
    std::erase_if(failures_, [&](const auto& entry) { return affected(entry.first); });
    emit regionsInvalidated(chunkRegion, dimension);
    if (dimension != viewportRequest_.dimension) return;
    if (viewportRequest_.overview) {
        overview_delivered_ = false;
        emit overviewReady({}, {}, -1);
        schedulePoll();
        return;
    }
    std::erase_if(delivered_, [&](const auto& entry) {
        if (!affected(entry.first)) return false;
        if (entry.second.empty) --empty_regions_;
        return true;
    });
    std::erase_if(pending_bakes_, affected);
    if (!active_ || !viewportRequest_.regions.isValid()) return;
    // These ranges are already sparse. Expanding them under the poll budget
    // also visits deleted regions, without scanning the index per rectangle.
    for (const QRect& rect : chunkRegion) {
        const QRect range(regionIndexAt(rect.topLeft()), regionIndexAt(rect.bottomRight()));
        const auto clipped = range.intersected(viewportRequest_.regions);
        if (clipped.isValid()) scan_ranges_.push_back({clipped, true});
    }
    scan_complete_ = false;
    requestCatchUp();
    schedulePoll();
}

bool TerrainDataProvider::regionInWindow(const region_pos& pos) const {
    return pos.dim == viewportRequest_.dimension && viewportRequest_.regions.contains(regionIndexAt(QPoint(pos.x, pos.z)));
}

TerrainTileKey TerrainDataProvider::currentKey(const region_pos& pos) const {
    return TerrainTileKey{pos.x, pos.z, pos.dim, viewportRequest_.blocksPerTexel, viewportRequest_.layer, viewportRequest_.projection};
}

void TerrainDataProvider::appendScanRange(int minRegionX, int minRegionZ, int maxRegionX, int maxRegionZ) {
    const QRect requested(minRegionX, minRegionZ, maxRegionX - minRegionX + 1, maxRegionZ - minRegionZ + 1);
    const QRect clipped = requested.intersected(viewportRequest_.regions);
    if (clipped.isValid()) scan_ranges_.push_back({clipped});
}

void TerrainDataProvider::expandScanBatch() {
    const auto [area, includeMissing] = scan_ranges_.front();
    scan_ranges_.pop_front();
    // Peel a small rectangle from the edge nearest the view centre. Keep
    // the remaining strips lazy, including when an indexed page is empty.
    constexpr int side = constant::COORDS_REGION_SIZE / constant::RW;
    const QPoint center = viewportRequest_.regions.center();
    const int w = std::min(side, area.width()), h = std::min(side, area.height());
    const int x = std::clamp(center.x() - w / 2, area.left(), area.right() - w + 1);
    const int z = std::clamp(center.y() - h / 2, area.top(), area.bottom() - h + 1);
    const QRect batch(x, z, w, h);
    if (area != batch) {
        const auto rest = QRegion(area).subtracted(batch);
        for (const QRect& part : rest) scan_ranges_.push_back({part, includeMissing});
    }
    const auto dimension = viewportRequest_.dimension;
    if (!includeMissing && loader_->chunkCoordsReady()) {
        for (const auto& pos : loader_->chunkCoords().terrainRegions(dimension, batch)) scan_queue_.push_back(pos);
    } else {
        for (int j = batch.top(); j <= batch.bottom(); ++j)
            for (int i = batch.left(); i <= batch.right(); ++i) scan_queue_.push_back({i * constant::RW, j * constant::RW, dimension});
    }
    sortScanQueueByCenter();
}

void TerrainDataProvider::sortScanQueueByCenter() {
    if (scan_queue_.size() < 2 || !viewportRequest_.regions.isValid()) return;
    const QRect& regions = viewportRequest_.regions;
    const double centerX = regions.left() + regions.width() / 2.0;
    const double centerZ = regions.top() + regions.height() / 2.0;
    const auto distanceSq = [&](const region_pos& pos) {
        const double dx = floorDiv(pos.x, constant::RW) - centerX;
        const double dz = floorDiv(pos.z, constant::RW) - centerZ;
        return dx * dx + dz * dz;
    };
    std::sort(scan_queue_.begin(), scan_queue_.end(),
              [&](const region_pos& a, const region_pos& b) { return distanceSq(a) < distanceSq(b); });
}

void TerrainDataProvider::rebuildFullScan() {
    scan_queue_.clear();
    scan_ranges_.clear();
    scan_complete_ = false;
    if (viewportRequest_.overview) return;
    if (!viewportRequest_.regions.isValid()) {
        window_regions_ = 0;
        return;
    }
    window_regions_ = static_cast<int>(
        std::min<qint64>(std::numeric_limits<int>::max(), qint64(viewportRequest_.regions.width()) * viewportRequest_.regions.height()));
    appendScanRange(viewportRequest_.regions.left(), viewportRequest_.regions.top(), viewportRequest_.regions.right(),
                    viewportRequest_.regions.bottom());
}

void TerrainDataProvider::rebuildPendingScan() {
    scan_ranges_.clear();
    scan_queue_.clear();
    scan_complete_ = false;
    for (const auto& key : pending_bakes_) {
        if (key.blocksPerTexel == viewportRequest_.blocksPerTexel && key.layer == viewportRequest_.layer &&
            key.projection == viewportRequest_.projection) {
            scan_queue_.push_back(region_pos{key.regionX, key.regionZ, key.dimension});
        }
    }
    sortScanQueueByCenter();
}

void TerrainDataProvider::syncLoaderTileRequest() {
    if (loader_) {
        loader_->setPendingTileRequest(TerrainTileRequest{viewportRequest_.blocksPerTexel, viewportRequest_.layer,
                                                          active_ && !viewportRequest_.overview, viewportRequest_.projection});
    }
}

void TerrainDataProvider::storeSnapshot(const TerrainTileKey& key, quint64 sourceRevision, const TerrainTileSnapshot& tile) {
    if (!sourceRevision || tile.color.isNull() || (key.projection == TerrainProjection::TopDown && tile.surface.isNull())) return;
    const qint64 bytes = tile.color.sizeInBytes() + tile.surface.sizeInBytes() + sizeof(CachedTile) + sizeof(TerrainTileKey) +
                         tile.areas.capacity() * sizeof(RegionHsa);
    ++snapshot_inserts_;
    snapshot_bytes_ += static_cast<quint64>(std::max<qint64>(bytes, 0));
    snapshot_cache_.insert(key, new CachedTile{sourceRevision, tile},
                           static_cast<int>(std::min<qint64>(bytes, std::numeric_limits<int>::max())));
}

void TerrainDataProvider::deliverSnapshot(const TerrainTileKey& key, quint64 sourceRevision, const TerrainTileSnapshot& tile) {
    const auto existing = delivered_.find(key);
    if (!fullTileRefresh() && existing != delivered_.end() && !existing->second.empty &&
        existing->second.sourceRevision == sourceRevision) {
        return;
    }
    if (existing != delivered_.end() && existing->second.empty) --empty_regions_;
    delivered_[key] = DeliveredInfo{sourceRevision, false, tile.areas};
    ++delivered_tiles_;
    const RenderTimingScope scope(timings_.get(), QStringLiteral("Tile delivery"));
    emit tileReady(key.regionX, key.regionZ, key.dimension, key.blocksPerTexel, key.layer, tile.color, tile.surface, tile.has_chunks);
}

void TerrainDataProvider::sampleTile(const TerrainTileKey& key, std::shared_ptr<const ChunkRegion> lease) {
    const quint64 ticket = ++next_sample_id_;
    if (!in_flight_.emplace(key, ticket).second) return;
    // The provider drains this pool before destruction. Only immutable input
    // crosses to the worker, and the queued callback is bound to the provider.
    tile_pool_.start([this, key, ticket, lease = std::move(lease)] {
        const auto tile = TerrainTiles::buildSnapshot(*lease, {key.regionX, key.regionZ, key.dimension}, key.blocksPerTexel, key.layer,
                                                      settings_.renderStyle, key.projection);
        QMetaObject::invokeMethod(
            this,
            [this, key, ticket, revision = lease->revision, tile] {
                const auto it = in_flight_.find(key);
                if (it == in_flight_.end() || it->second != ticket) {
                    ++stale_tile_tasks_;
                    return;
                }
                in_flight_.erase(it);
                // Edits revoke the ticket. LRU eviction alone does not invalidate pixels.
                acceptSnapshot(key, revision, tile);
                if (!scan_complete_) schedulePoll(1);
                maybeCompleteCatchUp();
            },
            Qt::QueuedConnection);
    });
}

void TerrainDataProvider::acceptSnapshot(const TerrainTileKey& key, quint64 revision, const TerrainTileSnapshot& tile) {
    const region_pos pos{key.regionX, key.regionZ, key.dimension};
    const bool wanted = active_ && !viewportRequest_.overview && regionInWindow(pos) && key == currentKey(pos);
    if (tile.color.isNull() || (key.projection == TerrainProjection::TopDown && tile.surface.isNull())) {
        if (wanted) retryFailed(key);
        return;
    }
    storeSnapshot(key, revision, tile);
    if (wanted) {
        pending_bakes_.erase(key);
        failures_.erase(key);
        deliverSnapshot(key, revision, tile);
    }
}

void TerrainDataProvider::deliverEmpty(const TerrainTileKey& key) {
    pending_bakes_.erase(key);
    failures_.erase(key);
    const auto it = delivered_.find(key);
    if (it != delivered_.end() && it->second.empty) return;
    delivered_[key] = DeliveredInfo{0, true, {}};
    ++empty_regions_;
    emit regionEmpty(key.regionX, key.regionZ, key.dimension, key.blocksPerTexel, key.layer);
}

void TerrainDataProvider::retryFailed(const TerrainTileKey& key) {
    // A failed read is not evidence of an empty region. Limit retries until
    // the viewport leaves this region or a content change resets its failure.
    if (++failures_[key] <= 2) {
        ++retries_;
        pending_bakes_.insert(key);
        schedulePoll(250);
    } else {
        pending_bakes_.erase(key);
    }
}

void TerrainDataProvider::onRegionReady(const RegionRenderResult& result) {
    if (!active_ || viewportRequest_.overview || !regionInWindow(result.pos)) return;
    if (!scan_complete_) schedulePoll(1);
    const auto key = currentKey(result.pos);
    pending_bakes_.erase(key);
    if (delivered_.contains(key) && !fullTileRefresh()) {
        maybeCompleteCatchUp();
        return;
    }
    if (!result.region || !result.region->valid) {
        if (loader_->chunkCoordsReady() &&
            loader_->chunkCoords().containsAnyChunk(result.pos.x, result.pos.z, result.pos.dim, constant::RW))
            retryFailed(key);
        else
            deliverEmpty(key);
    } else if (result.tile.blocks_per_texel == key.blocksPerTexel && result.tile.layer == key.layer &&
               result.tile.projection == key.projection) {
        in_flight_.erase(key);
        acceptSnapshot(key, result.region->revision, result.tile);
    } else {
        // The viewport changed LOD while LevelDB was being read.
        scan_queue_.push_front(result.pos);
        scan_complete_ = false;
        schedulePoll();
    }
    maybeCompleteCatchUp();
}

void TerrainDataProvider::maybeCompleteCatchUp() {
    if (!catch_up_ || !scan_complete_ || !pending_bakes_.empty() || hasRelevantInFlight()) return;
    catch_up_ = false;
    if (timings_) timings_->refillPrepared();
    emit metricsChanged();
    emit windowRefilled(viewportRequest_.blocksPerTexel, catch_up_generation_, viewportRequest_.regions, viewportRequest_.dimension,
                        viewportRequest_.layer);
}

bool TerrainDataProvider::hasRelevantInFlight() const {
    for (const auto& [key, ticket] : in_flight_) {
        const region_pos pos{key.regionX, key.regionZ, key.dimension};
        if (regionInWindow(pos) && key == currentKey(pos)) return true;
    }
    return false;
}

void TerrainDataProvider::processRegion(const region_pos& pos, int& submitted) {
    if (!regionInWindow(pos)) return;
    const RenderTimingScope regionScope(timings_.get(), QStringLiteral("Region"));
    const auto key = currentKey(pos);
    if (in_flight_.contains(key)) return;
    if (const auto failed = failures_.find(key); failed != failures_.end() && failed->second > 2) return;
    if (!fullTileRefresh()) {
        if (delivered_.contains(key)) return;
        // Invalidations purge snapshots at all levels, independent of region LRU lifetime.
        if (const auto* cached = snapshot_cache_.object(key)) {
            ++snapshot_hits_;
            pending_bakes_.erase(key);
            deliverSnapshot(key, cached->sourceRevision, cached->tile);
            return;
        }
    }
    const auto state = loader_->terrainRegionState(pos);
    if (state == AsyncLevelLoader::RegionState::Empty) {
        deliverEmpty(key);
    } else if (state == AsyncLevelLoader::RegionState::Ready) {
        pending_bakes_.erase(key);
        ++snapshot_misses_;
        if (auto lease = loader_->regionLease(pos)) {
            sampleTile(key, std::move(lease));
            ++submitted;
        } else {
            retryFailed(key);
        }
    } else {
        pending_bakes_.insert(key);
    }
}

void TerrainDataProvider::poll() {
    poll_timer_.stop();
    if (!active_ || !loader_ || !loader_->isOpen() || !viewportRequest_.regions.isValid()) return;
    if (viewportRequest_.overview) {
        buildOverview();
        if (!loader_->chunkCoordsReady()) schedulePoll(50);
        return;
    }

    const RenderTimingScope timing(timings_.get(), QStringLiteral("GUI terrain poll"));
    QElapsedTimer scan_timer;
    scan_timer.start();
    const bool unlimited = fullTileRefresh();
    const qint64 budget_ns = unlimited ? std::numeric_limits<qint64>::max() : poll_budget_ns;

    {
        const RenderTimingScope scope(timings_.get(), QStringLiteral("Viewport scheduler"));
        loader_->setRenderViewport(
            {viewportRequest_.regions.left() * constant::RW, viewportRequest_.regions.top() * constant::RW, viewportRequest_.dimension},
            {viewportRequest_.regions.right() * constant::RW, viewportRequest_.regions.bottom() * constant::RW,
             viewportRequest_.dimension});
    }

    if (scan_complete_ && !pending_bakes_.empty() && scan_queue_.empty()) rebuildPendingScan();

    int submitted = 0;
    const int bakeLimit = std::clamp(std::clamp(settings_.threadCount, 1, 64) * 6, 32, 256);
    bool backpressure = false;
    RenderTimingScope walk(timings_.get(), QStringLiteral("Visible regions"));
    while (!scan_queue_.empty() || !scan_ranges_.empty()) {
        if (submitted >= terrain_render_config::max_tiles_per_poll || scan_timer.nsecsElapsed() >= budget_ns) break;
        if (in_flight_.size() >= terrain_render_config::max_tile_samples || loader_->pendingBakeCount() >= bakeLimit) {
            backpressure = true;
            break;
        }
        if (scan_queue_.empty()) {
            expandScanBatch();
            if (scan_queue_.empty()) continue;
        }
        const auto pos = scan_queue_.front();
        scan_queue_.pop_front();
        processRegion(pos, submitted);
    }
    // A pass stopped by the per-poll tile cap is cheap work that only yielded to
    // keep the event loop moving. Resume almost immediately instead of waiting a
    // full frame: a large LOD catch-up has thousands of small coarse tiles, and
    // the old unconditional 16 ms gap turned that into seconds of frozen atlas
    // preparation. A pass stopped by the time budget still gets the full delay.
    const bool time_budget_used = scan_timer.nsecsElapsed() > budget_ns;

    if (scan_queue_.empty() && scan_ranges_.empty()) {
        scan_complete_ = true;
    }
    walk.next(QStringLiteral("Notifications"));
    poll_time_ms_ = scan_timer.nsecsElapsed() / 1.0e6;

    maybeCompleteCatchUp();
    if (!metrics_clock_.isValid() || metrics_clock_.elapsed() >= 250) {
        metrics_clock_.start();
        emit metricsChanged();
    }

    if (fullTileRefresh() && scan_complete_) {
        rebuildFullScan();
        schedulePoll(poll_interval_ms);
    } else if (!scan_complete_) {
        schedulePoll(time_budget_used || backpressure ? poll_interval_ms : 1);
    } else if (!pending_bakes_.empty() || !in_flight_.empty()) {
        // Completion signals normally wake us first. This slow pass only
        // recovers from a missed or dropped notification.
        schedulePoll(250);
    }
}
