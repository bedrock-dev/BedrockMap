#include "loader/chunkcoordsservice.h"

#include <QRunnable>
#include <exception>

#include "loguru/loguru.hpp"

ChunkCoordsService::ChunkCoordsService() { preload_pool_.setMaxThreadCount(1); }

ChunkCoordsService::~ChunkCoordsService() { close(); }

void ChunkCoordsService::start(bl::bedrock_level& level, bool overview) {
    close();
    if (overview) index_.beginOverviewScan();
    stop_.store(false, std::memory_order_release);
    overview_enabled_.store(overview, std::memory_order_release);
    state_ = State::Loading;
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
            state_ = State::Ready;
            emit preloadFinished();
            return;
        }
        overview_enabled_.store(false, std::memory_order_release);
        state_ = State::Failed;
        index_.clear();
        emit preloadFailed(error);
    }));
}

void ChunkCoordsService::stopPreload() {
    stop_.store(true, std::memory_order_release);
    preload_pool_.clear();
    preload_pool_.waitForDone();
    // A completed index remains readable while other world tasks drain.
    if (state() == State::Loading) {
        overview_enabled_ = false;
        state_ = State::Stopped;
    }
}

void ChunkCoordsService::close() {
    stopPreload();
    state_ = State::Disabled;
    overview_enabled_.store(false, std::memory_order_release);
    index_.clear();
}

void ChunkCoordsService::updateChunks(std::span<const std::pair<bl::chunk_pos, bool>> updates) {
    if (const auto phase = state(); phase != State::Loading && phase != State::Ready) return;
    index_.updateChunks(updates);
    if (!overviewEnabled()) return;
    std::vector<bl::chunk_pos> deleted;
    deleted.reserve(updates.size());
    for (const auto& [pos, present] : updates) {
        if (!present) deleted.push_back(pos);
    }
    index_.updateOverviews(deleted, 0);
}
