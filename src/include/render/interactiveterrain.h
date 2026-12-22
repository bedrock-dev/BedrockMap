#pragma once
#include "render/regioncachemanager.h"
#include "render/regionrenderscheduler.h"

class AsyncLevelLoader;

// Per-world interactive state. Only stopAndWait may run off the owner thread.
class InteractiveTerrain final : public QObject {
    Q_OBJECT
   public:
    explicit InteractiveTerrain(AsyncLevelLoader& loader);
    void setActive(bool active);
    void setViewport(const region_pos& min, const region_pos& max);
    void setRequest(const TerrainTileRequest& request);
    void reset();
    void stopAndWait() { scheduler_.stopAndWait(); }
    static QRegion redrawArea(const QRegion& edited, const setting::Settings& settings);
    void invalidate(const QRegion& redraw, int dimension);

    const ChunkRegion* find(const region_pos& pos, bool& empty, bool requireTile = false);
    const ChunkRegion* peek(const region_pos& pos);
    RegionCacheManager::RegionLease lease(const region_pos& pos);
    QImage slimeImage(const region_pos& pos) { return cache_.slimeChunkImage(pos); }
    int regionCount() const { return cache_.regionCount(); }
    int emptyCount() const { return cache_.emptyCount(); }
    int pendingCount() const { return scheduler_.pendingCount(); }
    int activeCount() const { return scheduler_.activeCount(); }
    std::vector<QString> debugInfo() const;

   signals:
    void regionBaked(const RegionRenderResult& result);

   private:
    bool absent(const region_pos& pos) const;
    AsyncLevelLoader& loader_;
    RegionCacheManager cache_;
    RegionRenderScheduler scheduler_;
    TerrainTileRequest request_;
    RegionTimer loadTimer_, renderTimer_;
    bool active_{true};
};
