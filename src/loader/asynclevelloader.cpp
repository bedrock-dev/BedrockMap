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
#include "loguru/loguru.hpp"
#include "render/oblique.h"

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
    : settings_(settings),
      cache_manager_(settings_),
      region_scheduler_(this),
      edit_service_(storage_, chunk_coords_service_, loaded_, preload_all_chunk_coords_) {
    connect(&chunk_coords_service_, &ChunkCoordsService::preloadProgress, this, &AsyncLevelLoader::chunkCoordsPreloadProgress,
            Qt::QueuedConnection);
    connect(&chunk_coords_service_, &ChunkCoordsService::preloadFinished, this, &AsyncLevelLoader::chunkCoordsPreloadFinished,
            Qt::QueuedConnection);
    connect(&chunk_coords_service_, &ChunkCoordsService::preloadFailed, this, &AsyncLevelLoader::chunkCoordsPreloadFailed,
            Qt::QueuedConnection);
    connect(
        &region_scheduler_, &RegionRenderScheduler::regionFinished, this,
        [this](RegionRenderResult result) {
            if (result.region && result.region->valid) {
                region_load_timer_.push(result.load_time);
                region_render_timer_.push(result.render_time);
                cache_manager_.insertRegion(result.pos, result.region);
            } else if (!chunkCoordsReady() || isRegionAbsent(result.pos)) {
                cache_manager_.insertEmpty(result.pos);
            }
            emit regionBaked(result);
        },
        Qt::DirectConnection);
}

ChunkRegion* AsyncLevelLoader::tryGetRegion(const region_pos& p, bool& empty) {
    empty = false;
    if (!this->loaded_) return nullptr;
    auto* region = cache_manager_.findRegion(p, empty);
    if (empty) return nullptr;
    if (region) return region;
    // Skip known-empty regions before scheduling a bake.
    if (isRegionAbsent(p)) {
        cache_manager_.insertEmpty(p);
        empty = true;
        return nullptr;
    }
    if (region_scheduler_.contains(p)) return nullptr;
    region_scheduler_.request(p, map_filter_, pending_tile_request_);
    return nullptr;
}

ChunkRegion* AsyncLevelLoader::peekRegion(const region_pos& p, bool& empty) {
    empty = false;
    if (!this->loaded_) return nullptr;
    return cache_manager_.peekRegion(p, empty);
}

bool AsyncLevelLoader::open(const std::string& path, const std::string& xor_key, std::shared_ptr<leveldb::Env> env) {
    world_spawn_position_.reset();
    local_player_position_.reset();
    this->loaded_ = this->storage_.open(path, xor_key, std::move(env));
    if (this->loaded_) {
        if (const auto spawn = storage_.level().dat().spawn_position()) {
            world_spawn_position_ = bl::vec3(spawn->x, spawn->y, spawn->z);
        }
        local_player_position_ = readLocalPlayerPosition(storage_.level());
        if (this->preload_all_chunk_coords_) {
            LOG_F(INFO, "Start loading all chunk cooords");
            chunk_coords_service_.start(storage_.level(), chunk_overview_enabled_);
        }
    }
    return this->loaded_;
}

AsyncLevelLoader::~AsyncLevelLoader() { this->close(); }

void AsyncLevelLoader::close() {
    // Perform storage shutdown on the caller's worker thread.
    if (this->thread() != QThread::currentThread()) {
        if (!loaded_.exchange(false, std::memory_order_acq_rel)) return;
        LOG_F(INFO, "Try close level");
        world_spawn_position_.reset();
        local_player_position_.reset();
        region_scheduler_.clear();
        chunk_coords_service_.close();
        storage_.close();
        return;
    }
    closeImpl();
}

void AsyncLevelLoader::closeImpl() {
    if (!this->loaded_) return;
    LOG_F(INFO, "Try close level");
    this->loaded_ = false;
    world_spawn_position_.reset();
    local_player_position_.reset();
    region_scheduler_.clear();
    chunk_coords_service_.close();
    this->storage_.close();  // close the level
    this->clearAllCache();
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
    if (!loaded_.load(std::memory_order_acquire) || !render_active_) return;
    region_scheduler_.setViewport(minRegion, maxRegion);
}

void AsyncLevelLoader::setFilter(const MapFilter& filter) { map_filter_ = filter; }

void AsyncLevelLoader::reloadFilteredRegions() {
    if (!loaded_.load(std::memory_order_acquire)) return;
    cache_manager_.clear();
    region_scheduler_.reset();
}

// Called after opening has settled and the owner has stopped dispatching renders.
// Keep the index and database alive for readers until final close on the owner thread.
void AsyncLevelLoader::waitForBackgroundTasks() {
    chunk_coords_service_.stopPreload();
    region_scheduler_.waitForDone();
}

void AsyncLevelLoader::setRenderActive(bool active) {
    if (render_active_ == active) return;
    render_active_ = active;
    cache_manager_.setActive(active);
    if (!loaded_.load(std::memory_order_acquire)) return;
    if (active) {
        region_scheduler_.resume();
    } else {
        region_scheduler_.pause();
    }
}

std::shared_ptr<const ChunkRegion> AsyncLevelLoader::regionLease(const region_pos& pos) {
    if (!loaded_.load(std::memory_order_acquire)) return {};
    bool empty = false;
    return cache_manager_.findRegionLease(pos, empty);
}

ChunkEditResult AsyncLevelLoader::createVoidChunks(std::span<const bl::chunk_pos> chunks) {
    return publishEdit(edit_service_.createVoidChunks(chunks));
}

ChunkEditResult AsyncLevelLoader::setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome) {
    return publishEdit(edit_service_.setChunkBiomes(chunks, biome));
}

ChunkEditResult AsyncLevelLoader::publishEdit(ChunkEditResult result) {
    if (!result.changed) return result;
    std::map<int, QRegion> changed;
    auto regions = result.affectedRegions;
    if (settings_.gpuOrthographicView && oblique::shadowStrength(settings_.renderStyle) > 0.f) {
        // The region immediately towards -Z can contain receivers of the
        // edited blocks. Keep the actual edit result limited to changed data.
        for (const auto& region : result.affectedRegions) regions.push_back({region.x, region.z - constant::RW, region.dim});
    }
    for (const auto& region : regions) changed[region.dim] += QRect(region.x, region.z, constant::RW, constant::RW);

    // Run inline on the loader thread, or queue without blocking a worker during close.
    QMetaObject::invokeMethod(
        this,
        [this, regions = std::move(regions), changed = std::move(changed)] {
            for (const auto& region : regions) {
                region_scheduler_.invalidate(region);
                cache_manager_.removeRegion(region);
            }
            emit dirtyChanged();
            for (const auto& [dim, area] : changed) emit chunksChanged(area, dim);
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

void AsyncLevelLoader::clearAllCache() {
    LOG_F(INFO, "Clear cache");
    cache_manager_.clear();
}

void AsyncLevelLoader::loadGlobalData(GlobalNBTLoadResult& result, std::atomic_bool& stop) {
    std::string value;
    LOG_F(INFO, "Loading Global Data(Others)");
    for (const auto key : bl::global_key::other_keys()) {
        const std::string key_string(key);
        if (storage_.level().load_raw(key_string, value)) {
            if (stop) break;
            result.otherData.append_nbt(key_string, value);
        }
    }

    LOG_F(INFO, "Loading Global Data(Portal)");
    if (storage_.level().load_raw("portals", value)) {
        result.portalData.append_nbt("portals", value);
    }

    LOG_F(INFO, "Loading Global Data(Village)");
    storage_.level().foreach_key_with_prefix(
        "VILLAGE_",
        [&result](std::string_view key, std::string_view value) {
            // Preserve the actual database key, including optional dimension segments.
            if (bl::village_key::parse(key).valid()) result.villageData.append_nbt(key, value);
        },
        stop, settings_.maxGlobalDataLoadCount);

    LOG_F(INFO, "Loading Global Data(Map)");
    storage_.level().foreach_key_with_prefix(
        "map_", [&result](const auto& key, const auto& value) { result.mapData.append_nbt(key, value); }, stop,
        settings_.maxGlobalDataLoadCount);
    if (settings_.filterEmptyMapItems) {
        std::erase_if(result.mapData.data(), [](const auto& record) {
            const auto* tag = record.second->get("colors");
            const auto* colors = tag ? tag->template as<const bl::nbt::byte_array_tag*>() : nullptr;
            if (!colors || !std::ranges::all_of(colors->value, [](int8_t byte) { return byte == 0; })) return false;
            // The collection owns the parsed tags. Only remove the in-memory record.
            delete record.second;
            return true;
        });
    }

    LOG_F(INFO, "Loading Global Data(Structures)");
    storage_.level().foreach_key_with_prefix(
        "structuretemplate_",
        [&result](const auto& key, const auto& value) {
            result.structuresData.emplace_back(std::string(key), QByteArray(value.data(), static_cast<qsizetype>(value.size())));
        },
        stop, settings_.maxGlobalDataLoadCount);

    LOG_F(INFO, "Loading Global Data(Player)");

    std::string local_player;
    if (storage_.level().load_raw("~local_player", local_player)) {
        result.playerData.append_nbt("~local_player", local_player);
    }
    storage_.level().foreach_key_with_prefix(
        "player_",
        [&result, &stop](std::string_view key, std::string_view value) {
            // 43:key with player_20f2a225-0aaa-3c7d-9e2d-c57b7ec01be5
            // 50:key with player_server_20f2a225-0aaa-3c7d-9e2d-c57b7ec01be5
            if (key.size() != 43 && key.size() != 50) return;
            result.playerData.append_nbt(key, value);
        },
        stop, settings_.maxGlobalDataLoadCount);
}

std::vector<QString> AsyncLevelLoader::debugInfo() {
    std::vector<QString> res;
    res.emplace_back("Region cache:");
    auto cacheInfo = cache_manager_.debugInfo();
    res.insert(res.end(), cacheInfo.begin(), cacheInfo.end());

    res.emplace_back("Background thread pool:");
    res.push_back(QString(" - Total threads: %1").arg(QString::number(settings_.threadCount)));

    res.emplace_back("Chunk Modify Cache");
    auto [e, ne] = edit_service_.chunkModifyCounts();
    res.push_back(QString(" - Modified: %1").arg(QString::number(ne)));
    res.push_back(QString(" - Delete: %1").arg(QString::number(e)));

    res.push_back(QString(" - Region tasks pending/active: %1/%2")
                      .arg(QString::number(region_scheduler_.pendingCount()), QString::number(region_scheduler_.activeCount())));
    res.push_back(
        QString("Region timer: %1 ms:")
            .arg(QString::number(static_cast<double>(this->region_render_timer_.mean() + this->region_load_timer_.mean()) / 1000.0)));
    res.push_back(QString(" - Region Load: %1 ms").arg(QString::number(static_cast<double>(this->region_load_timer_.mean()) / 1000.0)));
    res.push_back(QString(" - Region Render: %1 ms").arg(QString::number(static_cast<double>(this->region_render_timer_.mean()) / 1000.0)));
    return res;
}

AsyncLevelLoader::RegionState AsyncLevelLoader::terrainRegionState(const region_pos& rp) {
    const ChunkRegion* cached = nullptr;
    const auto state = regionState(rp, &cached);
    if (!cached) return state;
    const bool needsProjection = pending_tile_request_.projection == TerrainProjection::Oblique &&
                                 (cached->obliqueLayer != pending_tile_request_.layer || cached->obliqueImage.isNull());
    const bool needsGaps = !cached->shadow_gaps_ready && pending_tile_request_.needsShadowGaps(map_filter_, settings_.renderStyle);
    if (!needsProjection && !needsGaps) return state;
    // Reuse the scheduler to upgrade a region baked for a different view.
    if (!region_scheduler_.contains(rp)) region_scheduler_.request(rp, map_filter_, pending_tile_request_);
    return RegionState::Unloaded;
}

AsyncLevelLoader::RegionState AsyncLevelLoader::regionState(const region_pos& rp, const ChunkRegion** region) {
    if (region) *region = nullptr;
    if (!this->loaded_) return RegionState::Unloaded;
    bool null_region{false};
    auto* cached = this->tryGetRegion(rp, null_region);
    if (null_region) return RegionState::Empty;  // no chunk key under this region at all
    // Cached but not drawable yet: still baking, so it is not known to be empty.
    if (!cached || !cached->valid) return RegionState::Unloaded;
    if (region) *region = cached;
    return RegionState::Ready;
}

AsyncLevelLoader::ChunkPresence AsyncLevelLoader::chunkPresence(const bl::chunk_pos& pos) const {
    // Only the completed scan makes the index safe for worker reads.
    if (!chunk_coords_service_.ready()) return ChunkPresence::Unknown;
    return chunk_coords_service_.index().contains(pos) ? ChunkPresence::Present : ChunkPresence::Absent;
}

bool AsyncLevelLoader::isRegionAbsent(const region_pos& p) const {
    if (!chunk_coords_service_.ready()) return false;
    // Edit paths invalidate memoized empty regions before they are drawn again.
    return !chunk_coords_service_.index().containsAnyChunk(p.x, p.z, p.dim, constant::RW);
}

BlockTipsInfo AsyncLevelLoader::getBlockTips(const bl::block_pos& p, int dim) {
    if (!this->loaded_) return {};
    auto cp = p.to_chunk_pos();
    cp.dim = dim;
    auto rp = constant::c2r(cp);
    bool null_region{false};
    auto* region = this->tryGetRegion(rp, null_region);
    if (null_region || (!region)) return {};
    auto& info = region->tips_info_;
    return region->tips_info_[p.x - rp.x * 16][p.z - rp.z * 16];
}

std::string AsyncLevelLoader::getBlockName(const bl::block_pos& p, int dim) {
    if (!this->loaded_) return {};
    auto cp = p.to_chunk_pos();
    cp.dim = dim;
    auto rp = constant::c2r(cp);
    bool null_region{false};
    // only query already-cached regions; an unloaded region stays unloaded
    auto* region = this->peekRegion(rp, null_region);
    if (null_region || (!region)) return {};
    const auto& info = region->tips_info_[p.x - rp.x * 16][p.z - rp.z * 16];
    return region->blockName(info.block_id);
}

QImage AsyncLevelLoader::bakedSlimeChunkImage(const region_pos& rp) {
    // slime chunks only exist in the overworld
    if (rp.dim != 0) return {};
    return cache_manager_.slimeChunkImage(rp);
}
