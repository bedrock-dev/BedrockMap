#include "loader/chunkeditservice.h"

#include <set>
#include <type_traits>
#include <vector>

#include "loguru/loguru.hpp"

namespace {
    template <class T>
    ChunkEditResult closedWorld(std::span<const T> chunks) {
        ChunkEditResult result;
        result.failures.reserve(chunks.size());
        for (const auto& chunk : chunks) {
            if constexpr (std::is_same_v<T, bl::raw_chunk>)
                result.failures.push_back({chunk.pos(), ChunkEditFailure::Reason::WorldClosed});
            else
                result.failures.push_back({chunk, ChunkEditFailure::Reason::WorldClosed});
        }
        result.failed = result.failures.size();
        return result;
    }
}  // namespace

ChunkEditService::ChunkEditService(ChunkStorage& storage, ChunkCoordsService& coordsService, const std::atomic_bool& loaded,
                                   const bool& preloadAllChunkCoords)
    : storage_(storage), coords_service_(coordsService), loaded_(loaded), preload_all_chunk_coords_(preloadAllChunkCoords) {}

ChunkEditResult ChunkEditService::markChanged(std::span<const std::pair<bl::chunk_pos, bool>> updates) {
    if (preload_all_chunk_coords_) coords_service_.updateChunks(updates);
    std::set<region_pos> regions;
    for (const auto& update : updates) regions.insert(constant::c2r(update.first));
    return {updates.size(), 0, {regions.begin(), regions.end()}};
}

bool ChunkEditService::canEdit() const { return loaded_.load(std::memory_order_acquire); }

ChunkEditResult ChunkEditService::deleteChunks(std::span<const bl::chunk_pos> chunks) {
    std::lock_guard lock(operation_mutex_);
    if (!canEdit()) return closedWorld(chunks);
    std::vector<bl::chunk_pos> pending;
    const bool index_ready = preload_all_chunk_coords_ && coords_service_.ready();
    if (index_ready) {
        pending = coords_service_.index().presentChunks(chunks);
    } else {
        pending.reserve(chunks.size());
        for (const auto& pos : chunks) {
            if (storage_.containsChunk(pos)) pending.push_back(pos);
        }
    }
    if (pending.empty()) return {};

    storage_.putMissingChunks(pending);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(pending.size());
    for (const auto& pos : pending) updates.emplace_back(pos, false);
    return markChanged(updates);
}

ChunkEditResult ChunkEditService::putRawChunks(std::span<const bl::raw_chunk> chunks) {
    std::lock_guard lock(operation_mutex_);
    if (!canEdit()) return closedWorld(chunks);
    return stageRawChunks(chunks);
}

ChunkEditResult ChunkEditService::stageRawChunks(std::span<const bl::raw_chunk> chunks) {
    if (chunks.empty()) return {};

    storage_.putRawChunks(chunks);
    std::vector<std::pair<bl::chunk_pos, bool>> updates;
    updates.reserve(chunks.size());
    for (const auto& raw : chunks) updates.emplace_back(raw.pos(), true);
    auto result = markChanged(updates);
    coords_service_.updateOverviews(chunks);
    return result;
}

ChunkEditResult ChunkEditService::createVoidChunks(std::span<const bl::chunk_pos> chunks) {
    std::lock_guard lock(operation_mutex_);
    if (!canEdit()) return closedWorld(chunks);

    std::vector<bl::raw_chunk> staged;
    staged.reserve(chunks.size());
    for (const auto& pos : chunks) {
        auto raw = storage_.getRawChunk(pos);
        if (raw.has_value()) {
            raw->clear_terrain();
            staged.push_back(std::move(raw.value()));
        } else {
            staged.push_back(makeVoidRawChunk(pos));
        }
    }
    return stageRawChunks(staged);
}

ChunkEditResult ChunkEditService::setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome) {
    std::lock_guard lock(operation_mutex_);
    if (!canEdit()) return closedWorld(chunks);

    std::vector<bl::raw_chunk> staged;
    staged.reserve(chunks.size());
    std::vector<ChunkEditFailure> failures;
    for (const auto& pos : chunks) {
        auto raw = storage_.getRawChunk(pos);
        if (!raw)
            failures.push_back({pos, ChunkEditFailure::Reason::MissingOrUnreadable});
        else if (!bl::set_raw_chunk_biome(*raw, biome))
            failures.push_back({pos, ChunkEditFailure::Reason::BiomeUpdateFailed});
        else
            staged.push_back(std::move(*raw));
    }
    auto result = stageRawChunks(staged);
    result.failed = failures.size();
    result.failures = std::move(failures);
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
    return commitEdits({}, nullptr);
}

CommitResult ChunkEditService::commitEdits(const std::unordered_map<std::string, std::string>& globalModifies,
                                           const bl::nbt::compound_tag* levelDat) {
    std::lock_guard lock(operation_mutex_);
    if (!canEdit()) {
        return CommitResult::closed(storage_.isDirty() || !globalModifies.empty(), levelDat != nullptr);
    }
    return storage_.commit(globalModifies, levelDat);
}
