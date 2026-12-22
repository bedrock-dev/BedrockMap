#ifndef BEDROCKMAP_CHUNKCOORDSSERVICE_H
#define BEDROCKMAP_CHUNKCOORDSSERVICE_H

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <atomic>
#include <optional>
#include <span>
#include <utility>

#include "loader/chunkcoords.h"

namespace bl {
    class bedrock_level;
}

/// Coordinates the two-stage chunk coordinate index lifecycle for one level.
class ChunkCoordsService : public QObject {
    Q_OBJECT

   public:
    enum class State { Disabled, Loading, Ready, Failed, Stopped };
    ChunkCoordsService();
    ~ChunkCoordsService();

    void start(bl::bedrock_level& level, bool overview = false);
    void stopPreload();
    void close();

    State state() const { return state_.load(std::memory_order_acquire); }
    bool ready() const { return state() == State::Ready; }
    bool failed() const { return state() == State::Failed; }

    /// Mirror a batch of chunk writes into the index before reporting completion.
    void updateChunks(std::span<const std::pair<bl::chunk_pos, bool>> updates);
    void updateOverviews(std::span<const bl::raw_chunk> chunks) {
        if (overviewEnabled()) index_.updateOverviews(chunks);
    }
    bool overviewEnabled() const { return overview_enabled_.load(std::memory_order_acquire); }

    const ChunkCoordsIndex& index() const { return index_; }
    std::optional<ChunkCoordsBoundingBox> boundingBox(int dim) const { return index_.boundingBox(dim); }

   signals:
    /// Progress from the initial full-database scan.
    void preloadProgress(qulonglong scannedKeys, qulonglong chunks);
    /// Emitted after the scan switches to the interactive update phase.
    void preloadFinished();
    void preloadFailed(const QString& error);

   private:
    QThreadPool preload_pool_;
    std::atomic_bool stop_{false};
    std::atomic<State> state_{State::Disabled};
    std::atomic_bool overview_enabled_{false};
    ChunkCoordsIndex index_;
};

#endif  // BEDROCKMAP_CHUNKCOORDSSERVICE_H
