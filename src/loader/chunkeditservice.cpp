#include "loader/chunkeditservice.h"

#include <QCoreApplication>
#include <vector>

#include "loguru/loguru.hpp"
#include "render/regioncachemanager.h"

ChunkEditService::ChunkEditService(ChunkStorage& storage, RegionCacheManager& cacheManager, ChunkCoordsService& coordsService,
                                   const std::atomic_bool& loaded, const bool& preloadAllChunkCoords)
    : storage_(storage),
      cache_manager_(cacheManager),
      coords_service_(coordsService),
      loaded_(loaded),
      preload_all_chunk_coords_(preloadAllChunkCoords) {}

void ChunkEditService::markChanged(std::span<const std::pair<bl::chunk_pos, bool>> updates) {
    if (!preload_all_chunk_coords_) return;
    coords_service_.updateChunks(updates);
}

bl::chunk* ChunkEditService::getChunk(const bl::chunk_pos& pos, bl::chunk_load_policy policy) {
    if (!loaded_.load(std::memory_order_acquire)) return nullptr;
    return storage_.getChunk(pos, policy);
}

std::optional<bl::raw_chunk> ChunkEditService::getRawChunk(const bl::chunk_pos& pos) {
    if (!loaded_.load(std::memory_order_acquire)) return std::nullopt;
    return storage_.getRawChunk(pos);
}

void ChunkEditService::clearChunkCache(const bl::chunk_pos& pos) { cache_manager_.removeRegion(constant::c2r(pos)); }

bool ChunkEditService::canEdit() const { return loaded_.load(std::memory_order_acquire); }

ChunkEditResult ChunkEditService::deleteChunks(std::span<const bl::chunk_pos> chunks) {
    ChunkEditResult result;
    if (!canEdit()) {
        result.success = false;
        return result;
    }
    std::vector<bl::chunk_pos> pending;
    const bool index_ready = preload_all_chunk_coords_ && coords_service_.ready();
    if (index_ready) {
        pending = coords_service_.index().presentChunks(chunks);
    } else {
        pending.assign(chunks.begin(), chunks.end());
    }
    if (pending.empty()) return result;

    storage_.putMissingChunks(pending);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(pending.size());
    for (const auto& pos : pending) updates.emplace_back(pos, false);
    markChanged(updates);
    result.changed = pending.size();
    return result;
}

ChunkEditResult ChunkEditService::putRawChunks(std::span<const bl::raw_chunk> chunks) {
    ChunkEditResult result;
    if (!canEdit()) {
        result.success = false;
        return result;
    }
    if (chunks.empty()) return result;

    storage_.putRawChunks(chunks);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(chunks.size());
    for (const auto& raw : chunks) updates.emplace_back(raw.pos(), true);
    markChanged(updates);
    coords_service_.updateOverviews(chunks);
    result.changed = chunks.size();
    return result;
}

ChunkEditResult ChunkEditService::createVoidChunks(std::span<const bl::chunk_pos> chunks) {
    ChunkEditResult result;
    if (!canEdit()) {
        result.success = false;
        return result;
    }

    std::vector<bl::raw_chunk> staged;
    staged.reserve(chunks.size());
    for (const auto& pos : chunks) {
        auto raw = getRawChunk(pos);
        if (raw.has_value()) {
            raw->clear_terrain();
            staged.push_back(std::move(raw.value()));
        } else {
            staged.push_back(makeVoidRawChunk(pos));
        }
    }
    if (staged.empty()) return result;

    storage_.putRawChunks(staged);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(staged.size());
    for (const auto& raw : staged) updates.emplace_back(raw.pos(), true);
    markChanged(updates);
    coords_service_.updateOverviews(staged);
    result.changed = staged.size();
    return result;
}

ChunkEditResult ChunkEditService::setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome) {
    ChunkEditResult result;
    if (!canEdit()) {
        result.success = false;
        return result;
    }

    std::vector<bl::raw_chunk> staged;
    staged.reserve(chunks.size());
    for (const auto& pos : chunks) {
        auto raw = getRawChunk(pos);
        if (!raw.has_value() || !bl::set_raw_chunk_biome(raw.value(), biome)) {
            result.success = false;
            continue;
        }
        staged.push_back(std::move(raw.value()));
    }
    if (staged.empty()) return result;

    storage_.putRawChunks(staged);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(staged.size());
    for (const auto& raw : staged) updates.emplace_back(raw.pos(), true);
    markChanged(updates);
    coords_service_.updateOverviews(staged);
    result.changed = staged.size();
    return result;
}

bl::raw_chunk ChunkEditService::makeVoidRawChunk(const bl::chunk_pos& pos) const {
    const auto format = storage_.level().chunk_format();
    bl::raw_chunk created(pos);
    created.set_chunk_format(format);
    const auto marker = bl::is_new_chunk_format(format) ? bl::chunk_key::VersionNew : bl::chunk_key::VersionOld;
    created.set_normal(marker, std::string(1, static_cast<char>(format)));
    return created;
}

CommitResult ChunkEditService::commit() {
    LOG_F(INFO, "Commit chunks change");
    if (!loaded_.load(std::memory_order_acquire)) {
        return {false, QCoreApplication::translate("ChunkEditService", "The world database is not open.")};
    }
    return storage_.commit();
}

CommitResult ChunkEditService::commitEdits(const std::unordered_map<std::string, std::string>& globalModifies,
                                           const bl::nbt::compound_tag* levelDat) {
    if (!loaded_.load(std::memory_order_acquire)) {
        return {false, QCoreApplication::translate("ChunkEditService", "The world database is not open.")};
    }
    return storage_.commit(globalModifies, levelDat);
}
