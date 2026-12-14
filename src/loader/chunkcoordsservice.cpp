#include "loader/chunkcoordsservice.h"

#include <QRunnable>
#include <exception>

#include "loguru/loguru.hpp"

ChunkCoordsService::ChunkCoordsService() { preload_pool_.setMaxThreadCount(1); }

ChunkCoordsService::~ChunkCoordsService() { close(); }

void ChunkCoordsService::start(bl::bedrock_level& level, bool overview) {
    close();
    stop_.store(false, std::memory_order_release);
    overview_enabled_.store(overview, std::memory_order_release);
    preload_pool_.start(QRunnable::create([this, level_ptr = &level, overview] {
        const auto progress = [this](std::uint64_t scannedKeys, std::uint64_t chunks) {
            emit preloadProgress(static_cast<qulonglong>(scannedKeys), static_cast<qulonglong>(chunks));
        };
        ChunkCoordsLoadOptions options;
        options.build_overview = overview;
        QString error;
        bool loaded = false;
        try {
            loaded = index_.load(*level_ptr, stop_, progress, nullptr, options, &error);
        } catch (const std::exception& exception) {
            error = QString::fromUtf8(exception.what());
            LOG_F(WARNING, "Failed while preloading chunk coordinates: %s", exception.what());
        }
        if (stop_.load(std::memory_order_acquire)) return;
        if (loaded) {
            ready_.store(true, std::memory_order_release);
            emit preloadFinished();
            return;
        }
        overview_enabled_.store(false, std::memory_order_release);
        failed_.store(true, std::memory_order_release);
        index_.clear();
        emit preloadFailed(error);
    }));
}

void ChunkCoordsService::stopPreload() {
    stop_.store(true, std::memory_order_release);
    preload_pool_.clear();
    preload_pool_.waitForDone();
}

void ChunkCoordsService::close() {
    stopPreload();
    ready_.store(false, std::memory_order_release);
    overview_enabled_.store(false, std::memory_order_release);
    index_.clear();
    failed_.store(false, std::memory_order_release);
}

void ChunkCoordsService::updateChunks(std::span<const std::pair<bl::chunk_pos, bool>> updates) {
    if (failed()) return;
    index_.updateChunks(updates);
    if (!overviewEnabled()) return;
    std::vector<bl::chunk_pos> deleted;
    deleted.reserve(updates.size());
    for (const auto& [pos, present] : updates) {
        if (!present) deleted.push_back(pos);
    }
    index_.updateOverviews(deleted, 0);
}
