#ifndef BEDROCKMAP_ASYNCLEVELLOADER_H
#define BEDROCKMAP_ASYNCLEVELLOADER_H

#include <qimage.h>

#include <QRegion>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "base/config.h"
#include "bedrock_key.h"
#include "chunk.h"
#include "loader/chunkcoordsservice.h"
#include "loader/chunkeditservice.h"
#include "loader/chunkregion.h"
#include "loader/chunkstorage.h"
#include "loader/mapfilter.h"
#include "nbt.h"

class RenderTimings;
class InteractiveTerrain;

struct GlobalNBTLoadResult;

class AsyncLevelLoader : public QObject {
    Q_OBJECT

   signals:
    void dirtyChanged();
    /// Edited regions in chunk coordinates, independent of rendering settings.
    void chunksChanged(const QRegion& region, int dimension);
    /// Regions to redraw after stale bakes and cached terrain have been invalidated.
    void terrainInvalidated(const QRegion& region, int dimension);
    /// Published on the owner thread after validating the bake ticket.
    void regionBaked(const RegionRenderResult& result);
    /// Initial coordinate scan progress, forwarded from ChunkCoordsService.
    void chunkCoordsPreloadProgress(qulonglong scannedKeys, qulonglong chunks);
    /// The initial coordinate scan completed; the map can enter the
    /// interactive update phase.
    void chunkCoordsPreloadFinished();
    void chunkCoordsPreloadFailed(const QString& error);

   public:
    // AsyncLevelLoader and its region scheduler/cache are UI-thread owned.
    // Chunk tasks run on the scheduler pool while the loader remains open.
    explicit AsyncLevelLoader(const setting::Settings& settings);

    ~AsyncLevelLoader() override;
    [[nodiscard]] const setting::Settings& settings() const { return settings_; }

    void setTimings(std::shared_ptr<RenderTimings> timings) {
        const std::lock_guard lock(timings_mutex_);
        timings_ = std::move(timings);
    }
    [[nodiscard]] std::shared_ptr<RenderTimings> timings() const {
        const std::lock_guard lock(timings_mutex_);
        return timings_;
    }

    /// Cache and scheduler occupancy for debug surfaces: populated region tiles,
    /// known-empty markers and the bakes the shared scheduler has queued or running.
    [[nodiscard]] int regionCacheCount() const;
    [[nodiscard]] int emptyRegionCount() const;
    [[nodiscard]] int pendingBakeCount() const;
    [[nodiscard]] int activeBakeCount() const;

    bool open(const std::string& path, const std::string& xor_key, std::shared_ptr<leveldb::Env> env = {});

    void close();

    [[nodiscard]] std::vector<std::pair<std::string, int>> customDimensions() const;
    [[nodiscard]] std::unique_ptr<bl::nbt::compound_tag> levelDatSnapshot();

    // Borrow only during an open-world operation that finishes before close.
    // Direct database reads bypass staged edits. Use readChunk/getRawChunk for world queries.
    bl::bedrock_level& level() { return storage_.level(); }

    inline bool isOpen() const { return this->loaded_; }

    inline bool isDirty() const { return storage_.isDirty(); }

    void setFilter(const MapFilter& filter);

    const MapFilter& filter() const { return this->map_filter_; }
    /// Drop all baked regions and restart work with the current filter.
    void reloadFilteredRegions();

    void setTransparentVoid(bool v) { transparent_void_.store(v); }

    bool transparentVoid() const { return transparent_void_.load(); }

    /// Enable or disable indexing all chunk coordinates after opening a level.
    /// This setting must be applied before open().
    void setPreloadAllChunkCoords(bool enabled) {
        std::lock_guard lock(lifecycle_mutex_);
        if (!isOpen()) preload_all_chunk_coords_ = enabled;
    }

    bool preloadAllChunkCoords() const { return preload_all_chunk_coords_ && !chunk_coords_service_.failed(); }
    void setChunkOverviewEnabled(bool enabled) {
        std::lock_guard lock(lifecycle_mutex_);
        if (!isOpen()) chunk_overview_enabled_ = enabled;
    }
    bool chunkOverviewEnabled() const { return preload_all_chunk_coords_ && chunk_coords_service_.overviewEnabled(); }

    void setRenderViewport(const region_pos& minRegion, const region_pos& maxRegion);
    /// Pause render-driven bakes for a session that is no longer visible.
    /// Running work is allowed to finish; queued work is dropped.
    void setRenderActive(bool active);
    void waitForBackgroundTasks();
    void setPendingTileRequest(const TerrainTileRequest& request);
    /// Safe reference for sampling a region on a worker thread.
    [[nodiscard]] std::shared_ptr<const ChunkRegion> regionLease(const region_pos& pos);

    [[nodiscard]] ChunkCoordsService::State chunkIndexState() const { return chunk_coords_service_.state(); }
    bool chunkCoordsReady() const { return chunk_coords_service_.ready(); }

    const ChunkCoordsIndex& chunkCoords() const { return chunk_coords_service_.index(); }

    /// Positions cached while opening the LevelDB, in block coordinates.
    [[nodiscard]] std::optional<bl::vec3> worldSpawnPosition() const { return world_spawn_position_; }
    [[nodiscard]] std::optional<bl::vec3> localPlayerPosition() const { return local_player_position_; }

    [[nodiscard]] std::optional<ChunkCoordsBoundingBox> chunkCoordsBoundingBox(int dimension) const {
        if (!preload_all_chunk_coords_ || !chunk_coords_service_.ready()) return std::nullopt;
        return chunk_coords_service_.boundingBox(dimension);
    }

    void loadGlobalData(GlobalNBTLoadResult& result, std::atomic_bool& stop);

   public:
    /*region cache*/
    /// Region bake state: unloaded, known empty, or ready.
    enum class RegionState { Unloaded, Empty, Ready };
    RegionState terrainRegionState(const region_pos& rp);
    RegionState regionState(const region_pos& rp, const ChunkRegion** region);

    /// Staged edits take precedence over the coordinate index. An incomplete index cannot prove absence.
    enum class ChunkPresence { Unknown, Absent, Present };
    [[nodiscard]] ChunkPresence chunkPresence(const bl::chunk_pos& pos) const;

    /// Return the slime chunk mask for a region.
    QImage bakedSlimeChunkImage(const region_pos& rp);

    BlockTipsInfo getBlockTips(const bl::block_pos& p, int dim);

    std::string getBlockName(const bl::block_pos& p, int dim);

    /*Modify*/
    [[nodiscard]] std::unique_ptr<bl::chunk> readChunk(const bl::chunk_pos& p, bl::chunk_load_policy policy = bl::chunk_load_policy::All);
    /// Legacy callers take ownership of the returned pointer.
    [[nodiscard]] bl::chunk* getChunk(const bl::chunk_pos& p, bl::chunk_load_policy policy = bl::chunk_load_policy::All) {
        return readChunk(p, policy).release();
    }

    // Return a raw chunk from cache or storage.
    std::optional<bl::raw_chunk> getRawChunk(const bl::chunk_pos& p);

    ChunkEditResult deleteChunks(std::span<const bl::chunk_pos> chunks);
    ChunkEditResult putRawChunks(std::span<const bl::raw_chunk> chunks);

    [[nodiscard]] bl::raw_chunk makeVoidRawChunk(const bl::chunk_pos& p) const;
    ChunkEditResult createVoidChunks(std::span<const bl::chunk_pos> chunks);

    ChunkEditResult setChunkBiomes(std::span<const bl::chunk_pos> chunks, bl::biome biome);

    CommitResult commit();

    CommitResult commitEdits(const std::unordered_map<std::string, std::string>& globalModifies, const bl::nbt::compound_tag* levelDat);

    std::vector<QString> debugInfo();

    std::pair<int, int> chunkModifyCounts() const { return storage_.chunkModifyCounts(); }

   private:
    ChunkEditResult publishEdit(ChunkEditResult result);
    void clearClosedTerrain();
    RegionState lookupRegion(const region_pos& rp, const ChunkRegion** region, bool requireTile);
    InteractiveTerrain* ensureTerrain();

   private:
    const setting::Settings settings_;
    mutable std::mutex lifecycle_mutex_;
    std::atomic<quint64> generation_{0};
    bool cleanup_pending_{false};
    std::atomic_bool loaded_{false};
    ChunkStorage storage_;
    mutable std::mutex timings_mutex_;
    std::shared_ptr<RenderTimings> timings_;
    MapFilter map_filter_;
    std::atomic_bool transparent_void_{false};
    bool preload_all_chunk_coords_{false};
    bool chunk_overview_enabled_{false};
    std::optional<bl::vec3> world_spawn_position_;
    std::optional<bl::vec3> local_player_position_;
    ChunkCoordsService chunk_coords_service_;
    ChunkEditService edit_service_;
    std::unique_ptr<InteractiveTerrain> terrain_;
};

#endif  // BEDROCKMAP_ASYNCLEVELLOADER_H
