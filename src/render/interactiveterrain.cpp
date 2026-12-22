#include "render/interactiveterrain.h"

#include "loader/asynclevelloader.h"
#include "render/oblique.h"

InteractiveTerrain::InteractiveTerrain(AsyncLevelLoader& loader) : loader_(loader), cache_(loader.settings()), scheduler_(&loader) {
    connect(
        &scheduler_, &RegionRenderScheduler::regionFinished, this,
        [this](RegionRenderResult result) {
            if (!active_ || !loader_.isOpen()) return;
            if (result.region && result.region->valid) {
                loadTimer_.push(result.load_time);
                renderTimer_.push(result.render_time);
                cache_.insertRegion(result.pos, result.region);
            } else if (!loader_.chunkCoordsReady() || absent(result.pos)) {
                cache_.insertEmpty(result.pos);
            }
            emit regionBaked(result);
        },
        Qt::DirectConnection);
}

bool InteractiveTerrain::absent(const region_pos& p) const {
    return loader_.chunkCoordsReady() && !loader_.chunkCoords().containsAnyChunk(p.x, p.z, p.dim, constant::RW);
}

const ChunkRegion* InteractiveTerrain::find(const region_pos& p, bool& empty, bool requireTile) {
    auto* cached = cache_.findRegion(p, empty);
    if (empty) return nullptr;
    if (cached) {
        if (!requireTile) return cached;
        const bool needsProjection =
            request_.projection == TerrainProjection::Oblique && (cached->obliqueLayer != request_.layer || cached->obliqueImage.isNull());
        const bool needsGaps = !cached->shadow_gaps_ready && request_.needsShadowGaps(loader_.filter(), loader_.settings().renderStyle);
        if (!needsProjection && !needsGaps) return cached;
    } else if (absent(p)) {
        cache_.insertEmpty(p);
        empty = true;
        return nullptr;
    }
    if (active_ && !scheduler_.contains(p)) scheduler_.request(p, loader_.filter(), request_);
    return nullptr;
}

const ChunkRegion* InteractiveTerrain::peek(const region_pos& p) {
    bool empty = false;
    return cache_.peekRegion(p, empty);
}

RegionCacheManager::RegionLease InteractiveTerrain::lease(const region_pos& p) {
    bool empty = false;
    return cache_.findRegionLease(p, empty);
}

void InteractiveTerrain::setViewport(const region_pos& min, const region_pos& max) {
    if (active_) scheduler_.setViewport(min, max);
}

void InteractiveTerrain::setRequest(const TerrainTileRequest& request) {
    if (request_.projection != request.projection || request_.layer != request.layer ||
        request_.blocks_per_texel != request.blocks_per_texel || request_.enabled != request.enabled)
        scheduler_.reset();
    request_ = request;
}

void InteractiveTerrain::reset() {
    scheduler_.reset();
    cache_.clear();
}

void InteractiveTerrain::setActive(bool active) {
    if (active_ == active) return;
    active_ = active;
    cache_.setActive(active);
    if (!loader_.isOpen()) return;
    if (active) {
        scheduler_.resume();
    } else {
        scheduler_.pause();
    }
}

QRegion InteractiveTerrain::redrawArea(const QRegion& edited, const setting::Settings& settings) {
    QRegion redraw = edited;
    // A caster can shadow receivers in the adjacent region towards -Z.
    if (settings.gpuOrthographicView && oblique::shadowStrength(settings.renderStyle) > 0.f) redraw += edited.translated(0, -constant::RW);

    return redraw;
}

void InteractiveTerrain::invalidate(const QRegion& redraw, int dimension) {
    // The union also deduplicates neighbours that were themselves edited.
    for (const QRect& rect : redraw) {
        for (int z = rect.top(); z <= rect.bottom(); z += constant::RW) {
            for (int x = rect.left(); x <= rect.right(); x += constant::RW) {
                const region_pos pos{x, z, dimension};
                scheduler_.invalidate(pos);
                cache_.removeRegion(pos);
            }
        }
    }
}

std::vector<QString> InteractiveTerrain::debugInfo() const {
    std::vector<QString> res;
    res.emplace_back("Region cache:");
    auto cacheInfo = cache_.debugInfo();
    res.insert(res.end(), cacheInfo.begin(), cacheInfo.end());

    res.emplace_back("Background thread pool:");
    res.push_back(QString(" - Total threads: %1").arg(QString::number(loader_.settings().threadCount)));

    res.push_back(QString(" - Region tasks pending/active: %1/%2")
                      .arg(QString::number(scheduler_.pendingCount()), QString::number(scheduler_.activeCount())));
    res.push_back(QString("Region timer: %1 ms:")
                      .arg(QString::number(static_cast<double>(this->renderTimer_.mean() + this->loadTimer_.mean()) / 1000.0)));
    res.push_back(QString(" - Region Load: %1 ms").arg(QString::number(static_cast<double>(this->loadTimer_.mean()) / 1000.0)));
    res.push_back(QString(" - Region Render: %1 ms").arg(QString::number(static_cast<double>(this->renderTimer_.mean()) / 1000.0)));
    return res;
}
