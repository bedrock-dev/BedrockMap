#ifndef BEDROCKMAP_CHUNKSTORAGE_H
#define BEDROCKMAP_CHUNKSTORAGE_H

#include <QString>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

#include "bedrock_level.h"
#include "chunk.h"
#include "loader/rawchunkcache.h"
#include "nbt.h"

/// Result of persisting world edits. A failed commit carries a user-facing reason.
struct CommitResult {
    bool success{true};
    QString error;
    enum class State { NotRequested, Pending, Written, Failed };
    State levelDb{State::NotRequested};
    State levelDat{State::NotRequested};

    static CommitResult closed(bool databaseRequested, bool fileRequested);
    [[nodiscard]] bool partial() const { return levelDb == State::Written && levelDat == State::Failed; }
};

class ChunkStorage {
   public:
    bool open(const std::string& path, const std::string& xor_key, std::shared_ptr<leveldb::Env> env = {}) {
        level_.set_xor_key(xor_key, std::move(env));
        return level_.open(path);
    }
    // Closing the database alone preserves pending edits for a commit retry.
    void close() { level_.close(); }
    void discardEdits() {
        std::lock_guard lock(mutex_);
        cache_.clear();
    }

    bl::bedrock_level& level() { return level_; }
    const bl::bedrock_level& level() const { return level_; }

    bool isOpen() const { return level_.is_open(); }
    bool isDirty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.isDirty();
    }
    std::pair<int, int> chunkModifyCounts() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.chunkCounts();
    }
    [[nodiscard]] std::unique_ptr<bl::nbt::compound_tag> levelDatSnapshot();
    [[nodiscard]] std::unique_ptr<bl::chunk> readChunk(const bl::chunk_pos& pos, bl::chunk_load_policy policy);
    std::optional<bl::raw_chunk> getRawChunk(const bl::chunk_pos& pos);
    [[nodiscard]] std::optional<bool> stagedPresence(const bl::chunk_pos& pos) const {
        std::lock_guard lock(mutex_);
        return cache_.cachedPresence(pos);
    }
    bool containsChunk(const bl::chunk_pos& pos);
    void putMissingChunks(std::span<const bl::chunk_pos> chunks);
    void putRawChunks(std::span<const bl::raw_chunk> chunks);

    // Commit chunk and global database edits as one LevelDB batch, then persist
    // an optional level.dat snapshot. LevelDB and level.dat are separate
    // stores, so a level.dat write failure is reported and dirty state remains.
    CommitResult commit(const std::unordered_map<std::string, std::string>& globalModifies = {},
                        const bl::nbt::compound_tag* levelDat = nullptr);

   private:
    bl::bedrock_level level_{true};
    RawChunkCache cache_;
    mutable std::mutex mutex_;
};

#endif  // BEDROCKMAP_CHUNKSTORAGE_H
