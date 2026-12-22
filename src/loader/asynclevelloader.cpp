#include "loader/asynclevelloader.h"

#include <qglobal.h>
#include <qimage.h>
#include <qobject.h>

#include <QMetaObject>
#include <QObject>
#include <QThread>
#include <QtConcurrent>
#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "actor.h"
#include "base/config.h"
#include "bedrock_key.h"
#include "chunk.h"
#include "level_dat.h"
#include "loader/chunkregion.h"
#include "loader/globaldataservice.h"
#include "render/interactiveterrain.h"

namespace {
    std::optional<bl::vec3> readLocalPlayerPosition(bl::bedrock_level& level) {
        std::string raw;
        if (!level.load_raw("~local_player", raw)) return std::nullopt;
        bl::actor actor;
        if (!actor.deserialize(reinterpret_cast<const byte_t*>(raw.data()), raw.size())) return std::nullopt;
        return actor.pos();
    }
}  // namespace

AsyncLevelLoader::AsyncLevelLoader(const setting::Settings& settings)
    : settings_(settings), edit_service_(storage_, chunk_coords_service_, loaded_, preload_all_chunk_coords_) {}

InteractiveTerrain* AsyncLevelLoader::ensureTerrain() {
    if (!isOpen()) return nullptr;
    if (!terrain_) {
        std::lock_guard lock(lifecycle_mutex_);
        if (!isOpen()) return nullptr;
        terrain_ = std::make_unique<InteractiveTerrain>(*this);
        connect(terrain_.get(), &InteractiveTerrain::regionBaked, this, &AsyncLevelLoader::regionBaked, Qt::DirectConnection);
    }
    return terrain_.get();
}

bool AsyncLevelLoader::open(const std::string& path, const std::string& xor_key, std::shared_ptr<leveldb::Env> env) {
    std::lock_guard lock(lifecycle_mutex_);
    if (isOpen()) return false;
    if (cleanup_pending_) {
        if (thread() != QThread::currentThread()) return false;
        clearClosedTerrain();
    }
    if (!storage_.open(path, xor_key, std::move(env))) return false;
    if (const auto spawn = storage_.level().dat().spawn_position()) world_spawn_position_ = bl::vec3(spawn->x, spawn->y, spawn->z);
    local_player_position_ = readLocalPlayerPosition(storage_.level());
    const auto generation = ++generation_;
    if (preload_all_chunk_coords_) {
        // Disconnecting cannot retract a signal already queued by an older scan.
        connect(
            &chunk_coords_service_, &ChunkCoordsService::preloadProgress, this,
            [this, generation](qulonglong keys, qulonglong chunks) {
                if (generation == generation_) emit chunkCoordsPreloadProgress(keys, chunks);
            },
            Qt::QueuedConnection);
        connect(
            &chunk_coords_service_, &ChunkCoordsService::preloadFinished, this,
            [this, generation] {
                if (generation == generation_) emit chunkCoordsPreloadFinished();
            },
            Qt::QueuedConnection);
        connect(
            &chunk_coords_service_, &ChunkCoordsService::preloadFailed, this,
            [this, generation](const QString& error) {
                if (generation == generation_) emit chunkCoordsPreloadFailed(error);
            },
            Qt::QueuedConnection);
    }
    loaded_ = true;
    if (preload_all_chunk_coords_) chunk_coords_service_.start(storage_.level(), chunk_overview_enabled_);
    return true;
}

AsyncLevelLoader::~AsyncLevelLoader() { close(); }

void AsyncLevelLoader::close() {
    std::lock_guard lock(lifecycle_mutex_);
    if (loaded_.exchange(false)) {
        ++generation_;
        disconnect(&chunk_coords_service_, nullptr, this, nullptr);
        if (terrain_) terrain_->stopAndWait();
        chunk_coords_service_.close();
        storage_.close();
        storage_.discardEdits();
        world_spawn_position_.reset();
        local_player_position_.reset();
        cleanup_pending_ = bool(terrain_);
    }
    if (!cleanup_pending_) return;
    if (thread() == QThread::currentThread())
        clearClosedTerrain();
    else
        QMetaObject::invokeMethod(
            this,
            [this] {
                std::lock_guard lock(lifecycle_mutex_);
                if (cleanup_pending_) clearClosedTerrain();
            },
            Qt::QueuedConnection);
}

void AsyncLevelLoader::clearClosedTerrain() {
    terrain_.reset();
    cleanup_pending_ = false;
}

std::vector<std::pair<std::string, int>> AsyncLevelLoader::customDimensions() const {
    std::lock_guard lock(lifecycle_mutex_);
    if (!isOpen()) return {};
    const auto& table = storage_.level().custom_dimension_table();
    return {table.begin(), table.end()};
}

std::unique_ptr<bl::nbt::compound_tag> AsyncLevelLoader::levelDatSnapshot() {
    std::lock_guard lock(lifecycle_mutex_);
    if (!isOpen()) return {};
    return storage_.levelDatSnapshot();
}

std::unique_ptr<bl::chunk> AsyncLevelLoader::readChunk(const bl::chunk_pos& p, bl::chunk_load_policy policy) {
    return isOpen() ? storage_.readChunk(p, policy) : nullptr;
}

std::optional<bl::raw_chunk> AsyncLevelLoader::getRawChunk(const bl::chunk_pos& p) {
    return isOpen() ? storage_.getRawChunk(p) : std::nullopt;
}

ChunkEditResult AsyncLevelLoader::deleteChunks(std::span<const bl::chunk_pos> chunks) {
    return publishEdit(edit_service_.deleteChunks(chunks));
}

ChunkEditResult AsyncLevelLoader::putRawChunks(std::span<const bl::raw_chunk> chunks) {
    return publishEdit(edit_service_.putRawChunks(chunks));
}

bl::raw_chunk AsyncLevelLoader::makeVoidRawChunk(const bl::chunk_pos& p) const { return edit_service_.makeVoidRawChunk(p); }

void AsyncLevelLoader::setRenderViewport(const region_pos& minRegion, const region_pos& maxRegion) {
    if (isOpen() && terrain_) terrain_->setViewport(minRegion, maxRegion);
}
void AsyncLevelLoader::setPendingTileRequest(const TerrainTileRequest& request) {
    if (auto* terrain = request.enabled ? ensureTerrain() : terrain_.get()) terrain->setRequest(request);
}
void AsyncLevelLoader::setFilter(const MapFilter& filter) { map_filter_ = filter; }

void AsyncLevelLoader::reloadFilteredRegions() {
    if (!loaded_.load(std::memory_order_acquire)) return;
    if (terrain_) terrain_->reset();
}

// Called after opening has settled and the owner has stopped dispatching renders.
// Keep the index and database alive for readers until final close on the owner thread.
void AsyncLevelLoader::waitForBackgroundTasks() {
    std::lock_guard lock(lifecycle_mutex_);
    ++generation_;
    chunk_coords_service_.stopPreload();
    if (terrain_) terrain_->stopAndWait();
}

void AsyncLevelLoader::setRenderActive(bool active) {
    if (auto* terrain = active ? ensureTerrain() : terrain_.get()) terrain->setActive(active);
}

std::shared_ptr<const ChunkRegion> AsyncLevelLoader::regionLease(const region_pos& pos) {
    return isOpen() && terrain_ ? terrain_->lease(pos) : nullptr;
}

ChunkEditResult AsyncLevelLoader::createVoidChunks(std::span<const bl::chunk_pos> chunks) {
    return publishEdit(edit_service_.createVoidChunks(chunks));
}

ChunkEditResult AsyncLevelLoader::setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome) {
    return publishEdit(edit_service_.setChunkBiomes(chunks, biome));
}

ChunkEditResult AsyncLevelLoader::publishEdit(ChunkEditResult result) {
    if (!result.changed) return result;
    struct Change {
        QRegion edited;
        QRegion redraw;
    };
    std::map<int, Change> changes;
    for (const auto& region : result.affectedRegions) changes[region.dim].edited += QRect(region.x, region.z, constant::RW, constant::RW);

    // Invalidate all dimensions on the owner thread before notifying observers.
    QMetaObject::invokeMethod(
        this,
        [this, generation = generation_.load(), changes = std::move(changes)]() mutable {
            if (!isOpen() || generation != generation_) return;
            for (auto& [dim, change] : changes) {
                change.redraw = InteractiveTerrain::redrawArea(change.edited, settings_);
                if (terrain_) terrain_->invalidate(change.redraw, dim);
            }
            emit dirtyChanged();
            for (const auto& [dim, change] : changes) {
                emit chunksChanged(change.edited, dim);
                emit terrainInvalidated(change.redraw, dim);
            }
        },
        Qt::AutoConnection);
    return result;
}

CommitResult AsyncLevelLoader::commit() {
    const CommitResult result = edit_service_.commit();
    if (result.success) emit dirtyChanged();
    return result;
}

CommitResult AsyncLevelLoader::commitEdits(const std::unordered_map<std::string, std::string>& globalModifies,
                                           const bl::nbt::compound_tag* levelDat) {
    const CommitResult result = edit_service_.commitEdits(globalModifies, levelDat);
    if (result.success) emit dirtyChanged();
    return result;
}

void AsyncLevelLoader::loadGlobalData(GlobalNBTLoadResult& result, std::atomic_bool& stop) {
    GlobalDataService::load(storage_.level(), settings_.maxGlobalDataLoadCount, settings_.filterEmptyMapItems, result, stop);
}

int AsyncLevelLoader::regionCacheCount() const { return terrain_ ? terrain_->regionCount() : 0; }
int AsyncLevelLoader::emptyRegionCount() const { return terrain_ ? terrain_->emptyCount() : 0; }
int AsyncLevelLoader::activeBakeCount() const { return terrain_ ? terrain_->activeCount() : 0; }
int AsyncLevelLoader::pendingBakeCount() const { return terrain_ ? terrain_->pendingCount() : 0; }

std::vector<QString> AsyncLevelLoader::debugInfo() {
    auto res = terrain_ ? terrain_->debugInfo() : std::vector<QString>{};
    res.emplace_back("Chunk Modify Cache");
    auto [e, ne] = edit_service_.chunkModifyCounts();
    res.push_back(QString(" - Modified: %1").arg(QString::number(ne)));
    res.push_back(QString(" - Delete: %1").arg(QString::number(e)));

    return res;
}

AsyncLevelLoader::RegionState AsyncLevelLoader::terrainRegionState(const region_pos& rp) { return lookupRegion(rp, nullptr, true); }

AsyncLevelLoader::RegionState AsyncLevelLoader::regionState(const region_pos& rp, const ChunkRegion** region) {
    return lookupRegion(rp, region, false);
}

AsyncLevelLoader::RegionState AsyncLevelLoader::lookupRegion(const region_pos& rp, const ChunkRegion** region, bool requireTile) {
    if (region) *region = nullptr;
    auto* terrain = ensureTerrain();
    if (!terrain) return RegionState::Unloaded;
    bool null_region = false;
    auto* cached = terrain->find(rp, null_region, requireTile);
    if (null_region) return RegionState::Empty;  // no chunk key under this region at all
    // Cached but not drawable yet: still baking, so it is not known to be empty.
    if (!cached || !cached->valid) return RegionState::Unloaded;
    if (region) *region = cached;
    return RegionState::Ready;
}

AsyncLevelLoader::ChunkPresence AsyncLevelLoader::chunkPresence(const bl::chunk_pos& pos) const {
    if (const auto staged = storage_.stagedPresence(pos)) return *staged ? ChunkPresence::Present : ChunkPresence::Absent;
    // Only the completed scan makes the index safe for worker reads.
    if (!chunk_coords_service_.ready()) return ChunkPresence::Unknown;
    return chunk_coords_service_.index().contains(pos) ? ChunkPresence::Present : ChunkPresence::Absent;
}

BlockTipsInfo AsyncLevelLoader::getBlockTips(const bl::block_pos& p, int dim) {
    if (!this->loaded_) return {};
    auto cp = p.to_chunk_pos();
    cp.dim = dim;
    auto rp = constant::c2r(cp);
    const ChunkRegion* region = nullptr;
    if (regionState(rp, &region) != RegionState::Ready) return {};
    return region->tips_info_[p.x - rp.x * 16][p.z - rp.z * 16];
}

std::string AsyncLevelLoader::getBlockName(const bl::block_pos& p, int dim) {
    if (!this->loaded_) return {};
    auto cp = p.to_chunk_pos();
    cp.dim = dim;
    auto rp = constant::c2r(cp);
    auto* region = terrain_ ? terrain_->peek(rp) : nullptr;
    if (!region) return {};
    const auto& info = region->tips_info_[p.x - rp.x * 16][p.z - rp.z * 16];
    return region->blockName(info.block_id);
}

QImage AsyncLevelLoader::bakedSlimeChunkImage(const region_pos& rp) {
    // slime chunks only exist in the overworld
    if (rp.dim != 0) return {};
    auto* terrain = ensureTerrain();
    return terrain ? terrain->slimeImage(rp) : QImage{};
}
