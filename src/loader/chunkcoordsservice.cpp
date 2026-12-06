#include "loader/chunkcoordsservice.h"

#include <QRunnable>

ChunkCoordsService::ChunkCoordsService() { preload_pool_.setMaxThreadCount(1); }

ChunkCoordsService::~ChunkCoordsService() { close(); }

void ChunkCoordsService::start(bl::bedrock_level& level, std::function<void()> ready, bool overview) {
    close();
    stop_.store(false, std::memory_order_release);
    overview_enabled_.store(overview, std::memory_order_release);
    preload_pool_.start(QRunnable::create([this, level_ptr = &level, ready = std::move(ready), overview]() mutable {
        const auto progress = [this](std::uint64_t scannedKeys, std::uint64_t chunks) {
            emit preloadProgress(static_cast<qulonglong>(scannedKeys), static_cast<qulonglong>(chunks));
        };
        ChunkCoordsLoadOptions options;
        options.build_overview = overview;
        if (index_.load(*level_ptr, stop_, progress, nullptr, options) && !stop_.load(std::memory_order_acquire)) {
            ready_.store(true, std::memory_order_release);
            emit preloadFinished();
            if (ready) ready();
        }
    }));
}

void ChunkCoordsService::close() {
    stop_.store(true, std::memory_order_release);
    preload_pool_.clear();
    preload_pool_.waitForDone();
    ready_.store(false, std::memory_order_release);
    overview_enabled_.store(false, std::memory_order_release);
    index_.clear();
}

void ChunkCoordsService::updateChunks(std::span<const std::pair<bl::chunk_pos, bool>> updates) {
    index_.updateChunks(updates);
    if (!overviewEnabled()) return;
    std::vector<bl::chunk_pos> deleted;
    deleted.reserve(updates.size());
    for (const auto& [pos, present] : updates) {
        if (!present) deleted.push_back(pos);
    }
    index_.updateOverviews(deleted, 0);
}
