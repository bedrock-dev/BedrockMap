#ifndef BEDROCKMAP_CHUNKEDITSERVICE_H
#define BEDROCKMAP_CHUNKEDITSERVICE_H

#include <atomic>
#include <cstddef>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>

#include "chunk.h"
#include "loader/chunkcoordsservice.h"
#include "loader/chunkstorage.h"

class RegionCacheManager;

struct ChunkEditResult {
    bool success{true};
    std::size_t changed{0};
};

/// Owns mutable chunk operations for one open level.
///
/// The loader remains the public facade, while this service keeps editing and
/// persistence concerns independent from region rendering and scheduling.
class ChunkEditService {
   public:
    ChunkEditService(ChunkStorage& storage, RegionCacheManager& cacheManager, ChunkCoordsService& coordsService,
                     const std::atomic_bool& loaded, const bool& preloadAllChunkCoords);

    bl::chunk* getChunk(const bl::chunk_pos& pos, bl::chunk_load_policy policy);
    std::optional<bl::raw_chunk> getRawChunk(const bl::chunk_pos& pos);

    ChunkEditResult deleteChunks(std::span<const bl::chunk_pos> chunks);
    ChunkEditResult putRawChunks(std::span<const bl::raw_chunk> chunks);
    [[nodiscard]] bl::raw_chunk makeVoidRawChunk(const bl::chunk_pos& pos) const;
    ChunkEditResult createVoidChunks(std::span<const bl::chunk_pos> chunks);
    ChunkEditResult setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome);

    void clearChunkCache(const bl::chunk_pos& pos);

    CommitResult commit();
    CommitResult commitEdits(const std::unordered_map<std::string, std::string>& globalModifies, const bl::nbt::compound_tag* levelDat);

    std::pair<int, int> chunkModifyCounts() const { return storage_.chunkModifyCounts(); }

   private:
    bool canEdit() const;
    void markChanged(std::span<const std::pair<bl::chunk_pos, bool>> updates);

    ChunkStorage& storage_;
    RegionCacheManager& cache_manager_;
    ChunkCoordsService& coords_service_;
    const std::atomic_bool& loaded_;
    const bool& preload_all_chunk_coords_;
};

#endif  // BEDROCKMAP_CHUNKEDITSERVICE_H
