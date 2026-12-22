#ifndef BEDROCKMAP_CHUNKEDITSERVICE_H
#define BEDROCKMAP_CHUNKEDITSERVICE_H

#include <atomic>
#include <cstddef>
#include <mutex>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "base/config.h"
#include "chunk.h"
#include "loader/chunkcoordsservice.h"
#include "loader/chunkstorage.h"

struct ChunkEditFailure {
    enum class Reason { WorldClosed, MissingOrUnreadable, BiomeUpdateFailed };
    bl::chunk_pos pos;
    Reason reason;
};

struct ChunkEditResult {
    std::size_t changed{};
    std::size_t failed{};
    std::vector<region_pos> affectedRegions;
    std::vector<ChunkEditFailure> failures;

    explicit operator bool() const { return failed == 0; }
};

/// Owns mutable chunk operations for one open level.
///
/// The loader remains the public facade, while this service keeps editing and
/// persistence concerns independent from region rendering and scheduling.
class ChunkEditService {
   public:
    ChunkEditService(ChunkStorage& storage, ChunkCoordsService& coordsService, const std::atomic_bool& loaded,
                     const bool& preloadAllChunkCoords);

    ChunkEditResult deleteChunks(std::span<const bl::chunk_pos> chunks);
    ChunkEditResult putRawChunks(std::span<const bl::raw_chunk> chunks);
    [[nodiscard]] bl::raw_chunk makeVoidRawChunk(const bl::chunk_pos& pos) const;
    ChunkEditResult createVoidChunks(std::span<const bl::chunk_pos> chunks);
    ChunkEditResult setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome);

    CommitResult commit();
    CommitResult commitEdits(const std::unordered_map<std::string, std::string>& globalModifies, const bl::nbt::compound_tag* levelDat);

    std::pair<int, int> chunkModifyCounts() const { return storage_.chunkModifyCounts(); }

   private:
    bool canEdit() const;
    ChunkEditResult stageRawChunks(std::span<const bl::raw_chunk> chunks);

    // Serialize each read/modify/stage sequence, including index updates, with commits.
    std::mutex operation_mutex_;
    ChunkEditResult markChanged(std::span<const std::pair<bl::chunk_pos, bool>> updates);

    ChunkStorage& storage_;
    ChunkCoordsService& coords_service_;
    const std::atomic_bool& loaded_;
    const bool& preload_all_chunk_coords_;
};

#endif  // BEDROCKMAP_CHUNKEDITSERVICE_H
