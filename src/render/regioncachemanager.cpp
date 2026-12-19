#include "render/regioncachemanager.h"

#include <QColor>
#include <algorithm>
#include <limits>

#include "render/terraintiles.h"

namespace {
    constexpr qsizetype mib = 1024 * 1024;
}  // namespace

RegionCacheManager::RegionCacheManager(const setting::Settings& settings)
    : settings_(settings),
      region_cache_(regionCacheBudget(true)),
      invalid_cache_(settings_.emptyRegionCacheSize),
      owner_thread_(QThread::currentThread()) {
    slime_chunk_cache_ = std::make_unique<QCache<region_pos, QImage>>(slimeCacheLimit());
}

void RegionCacheManager::assertOwnerThread() const {
    Assert(QThread::currentThread() == owner_thread_, "RegionCacheManager",
           "region and image caches must be accessed from the owning thread");
}

ChunkRegion* RegionCacheManager::findRegion(const region_pos& pos, bool& empty) {
    assertOwnerThread();
    empty = false;
    auto* invalid = invalid_cache_.object(pos);
    if (invalid) {
        ++cache_hits_;
        empty = true;
        return nullptr;
    }
    auto* cached = region_cache_.object(pos);
    if (cached)
        ++cache_hits_;
    else
        ++cache_misses_;
    return cached ? cached->region.get() : nullptr;
}

ChunkRegion* RegionCacheManager::peekRegion(const region_pos& pos, bool& empty) { return findRegion(pos, empty); }

RegionCacheManager::RegionLease RegionCacheManager::findRegionLease(const region_pos& pos, bool& empty) {
    assertOwnerThread();
    empty = false;
    if (invalid_cache_.object(pos)) {
        empty = true;
        return {};
    }
    auto* cached = region_cache_.object(pos);
    return cached ? cached->region : RegionLease{};
}

void RegionCacheManager::insertRegion(const region_pos& pos, std::shared_ptr<ChunkRegion> region) {
    assertOwnerThread();
    ++inserts_;
    const auto bytes = region->estimatedBytes();
    invalid_cache_.remove(pos);
    region_cache_.insert(pos, new CachedRegion{std::move(region)}, bytes);
}

void RegionCacheManager::insertEmpty(const region_pos& pos) {
    assertOwnerThread();
    invalid_cache_.insert(pos, new char(0));
}

void RegionCacheManager::removeRegion(const region_pos& pos) {
    assertOwnerThread();
    region_cache_.remove(pos);
    invalid_cache_.remove(pos);
}

int RegionCacheManager::regionCount() const { return region_cache_.size(); }

int RegionCacheManager::emptyCount() const { return invalid_cache_.size(); }

void RegionCacheManager::clear() {
    assertOwnerThread();
    region_cache_.clear();
    invalid_cache_.clear();
    slime_chunk_cache_->clear();
}

void RegionCacheManager::setActive(bool active) {
    assertOwnerThread();
    if (active_ == active) return;
    active_ = active;
    region_cache_.setMaxCost(regionCacheBudget(active));
    invalid_cache_.setMaxCost(active ? settings_.emptyRegionCacheSize : std::min(4096, settings_.emptyRegionCacheSize));
    slime_chunk_cache_->setMaxCost(slimeCacheLimit());
}

qsizetype RegionCacheManager::regionCacheBudget(bool active) const {
    const auto& config = settings_;
    // Every region costs at least sizeof(ChunkRegion), preserving the old
    // entry limit even when the byte budget is set higher.
    const qint64 byCount = (qint64(std::max(1, config.regionCacheSize)) + 1) * sizeof(ChunkRegion) - 1;
    const qint64 bytes = std::min({byCount, qint64(config.regionCacheSizeMB) * mib, qint64(std::numeric_limits<qsizetype>::max())});
    if (active) return static_cast<qsizetype>(bytes);
    return std::min<qsizetype>(bytes / 4, 16 * mib);
}

int RegionCacheManager::slimeCacheLimit() const {
    if (!active_) return 128;
#ifdef Q_OS_ANDROID
    return 1024;
#else
    return 8192;
#endif
}

QImage RegionCacheManager::slimeChunkImage(const region_pos& pos) {
    assertOwnerThread();
    if (pos.dim != 0) return {};
    auto* image = slime_chunk_cache_->operator[](pos);
    if (image) return *image;

    QImage result(constant::RW << 4, constant::RW << 4, QImage::Format_Indexed8);
    result.setColor(0, qRgba(0, 0, 0, 0));
    result.setColor(1, qRgba(29, 145, 44, 190));
    for (int rw = 0; rw < constant::RW; ++rw) {
        for (int rh = 0; rh < constant::RW; ++rh) {
            bl::chunk_pos chunkPos(pos.x + rw, pos.z + rh, pos.dim);
            const auto color = chunkPos.is_slime() ? 1 : 0;
            for (int x = 0; x < 16; ++x) {
                for (int z = 0; z < 16; ++z) result.setPixel((rw << 4) + x, (rh << 4) + z, color);
            }
        }
    }
    slime_chunk_cache_->insert(pos, new QImage(result));
    return result;
}

std::vector<QString> RegionCacheManager::debugInfo() const {
    assertOwnerThread();
    std::vector<QString> result;
    result.emplace_back(QString("Region cache: %1 entries, %2/%3 MiB estimated (%4)")
                            .arg(region_cache_.size())
                            .arg(region_cache_.totalCost() / double(mib), 0, 'f', 1)
                            .arg(region_cache_.maxCost() / double(mib), 0, 'f', 1)
                            .arg(active_ ? QStringLiteral("active") : QStringLiteral("background")));
    const quint64 lookups = cache_hits_ + cache_misses_;
    const double hit_rate = lookups ? 100.0 * static_cast<double>(cache_hits_) / static_cast<double>(lookups) : 0.0;
    result.emplace_back(
        QString("Region cache lookups: hit %1/%2 (%3%), inserts %4").arg(cache_hits_).arg(lookups).arg(hit_rate, 0, 'f', 1).arg(inserts_));
    result.emplace_back(QString("Null region cache: %1/%2 entries").arg(invalid_cache_.size()).arg(invalid_cache_.maxCost()));
    result.push_back(QString("Slime Chunk cache: %1/%2")
                         .arg(QString::number(slime_chunk_cache_->totalCost()), QString::number(slime_chunk_cache_->maxCost())));
    return result;
}
