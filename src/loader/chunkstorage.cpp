#include "loader/chunkstorage.h"

#include <leveldb/write_batch.h>

#include <QCoreApplication>
#include <QtEndian>
#include <limits>
#include <memory>

#include "io/documentio.h"
#include "loguru/loguru.hpp"

std::unique_ptr<bl::nbt::compound_tag> ChunkStorage::levelDatSnapshot() {
    // A successful commit replaces the owned root under this same lock.
    std::lock_guard lock(mutex_);
    if (!isOpen()) return {};
    auto* root = level_.dat().root();
    if (!root) return {};
    return std::unique_ptr<bl::nbt::compound_tag>(static_cast<bl::nbt::compound_tag*>(root->copy()));
}

std::unique_ptr<bl::chunk> ChunkStorage::readChunk(const bl::chunk_pos& pos, bl::chunk_load_policy policy) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (cache_.hasChunk(pos)) return cache_.readChunk(pos, policy);
    }
    return level_.read_chunk(pos, policy);
}

std::optional<bl::raw_chunk> ChunkStorage::getRawChunk(const bl::chunk_pos& pos) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (cache_.hasChunk(pos)) return cache_.getRawChunk(pos);
    }
    bl::raw_chunk raw(pos);
    if (raw.read(level_)) return raw;
    return std::nullopt;
}

bool ChunkStorage::containsChunk(const bl::chunk_pos& pos) {
    if (const auto present = stagedPresence(pos)) return *present;
    // The empty policy reads only the version markers, not the chunk payload.
    return bl::raw_chunk(pos).read(level_, bl::chunk_load_policy{});
}

void ChunkStorage::putMissingChunks(std::span<const bl::chunk_pos> chunks) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& pos : chunks) cache_.putMissing(pos);
}

void ChunkStorage::putRawChunks(std::span<const bl::raw_chunk> chunks) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& raw : chunks) cache_.putChunk(raw.pos(), raw);
}

CommitResult CommitResult::closed(bool databaseRequested, bool fileRequested) {
    return {false, QCoreApplication::translate("ChunkEditService", "The world database is not open."),
            databaseRequested ? State::Pending : State::NotRequested, fileRequested ? State::Pending : State::NotRequested};
}

CommitResult ChunkStorage::commit(const std::unordered_map<std::string, std::string>& globalModifies,
                                  const bl::nbt::compound_tag* levelDat) {
    std::lock_guard<std::mutex> lock(mutex_);
    using State = CommitResult::State;
    const bool writeDb = !cache_.empty() || !globalModifies.empty();
    if (!isOpen()) return CommitResult::closed(writeDb, levelDat != nullptr);
    if (!writeDb && !levelDat) return {};
    CommitResult result;
    if (writeDb) result.levelDb = State::Pending;
    if (levelDat) result.levelDat = State::Pending;

    leveldb::WriteBatch batch;
    if (!cache_.empty()) cache_.commit(level_, batch);
    for (const auto& kv : globalModifies) {
        if (kv.second.empty()) {
            batch.Delete(kv.first);
        } else {
            batch.Put(kv.first, kv.second);
        }
    }

    // Serialize before touching either store. The copied root is installed in
    // memory only after the file write succeeds.
    std::string levelDatRaw;
    std::unique_ptr<bl::nbt::compound_tag> levelDatCopy;
    if (levelDat) {
        levelDatCopy.reset(dynamic_cast<bl::nbt::compound_tag*>(levelDat->copy()));
        const auto& header = level_.dat().header();
        const auto* original = level_.dat().root();
        if (!levelDatCopy || !original || header.size() != 8) {
            LOG_F(ERROR, "Failed to copy level.dat NBT before commit");
            return {false, QCoreApplication::translate("ChunkStorage", "Could not prepare level.dat data for saving."), result.levelDb,
                    State::Failed};
        }
        // The editor labels the root "level.dat". Keep the original NBT name on disk.
        levelDatCopy->set_key(original->key());
        levelDatRaw = header;
        bl::nbt::writer(levelDatRaw).write_tag(*levelDatCopy);
        const auto size = levelDatRaw.size() - header.size();
        if (size > std::numeric_limits<quint32>::max())
            return {false, QCoreApplication::translate("ChunkStorage", "Could not prepare level.dat data for saving."), result.levelDb,
                    State::Failed};
        qToLittleEndian<quint32>(static_cast<quint32>(size), levelDatRaw.data() + 4);
    }

    if (writeDb) {
        const auto status = level_.db()->Write(leveldb::WriteOptions(), &batch);
        if (!status.ok()) {
            LOG_F(ERROR, "Failed to commit LevelDB changes: %s", status.ToString().c_str());
            return {false,
                    QCoreApplication::translate("ChunkStorage", "Could not save LevelDB data: %1")
                        .arg(QString::fromStdString(status.ToString())),
                    State::Failed, result.levelDat};
        }
        result.levelDb = State::Written;
    }

    if (levelDat) {
        // level.dat is an ordinary file, so it goes through the VFS rather than LevelDB's Env.
        const auto levelDatPath = QString::fromStdString(level_.root_path() + "/" + bl::bedrock_level::LEVEL_DATA);
        const QString error = io::DocumentIo::writeBytes(
            QUrl::fromLocalFile(levelDatPath), QByteArray(levelDatRaw.data(), static_cast<qsizetype>(levelDatRaw.size())), {false});
        if (!error.isEmpty()) {
            LOG_F(ERROR, "Cannot save level.dat: %s", error.toStdString().c_str());
            if (writeDb) {
                LOG_F(ERROR, "LevelDB changes committed, but level.dat could not be replaced; edits remain dirty for retry");
            }
            const auto message = writeDb ? QCoreApplication::translate(
                                               "ChunkStorage", "LevelDB data was saved, but level.dat could not be written to %1: %2")
                                         : QCoreApplication::translate("ChunkStorage", "Could not write level.dat to %1: %2");
            return {false, message.arg(levelDatPath, error), result.levelDb, State::Failed};
        }
        result.levelDat = State::Written;
    }

    if (levelDatCopy) level_.dat().set_nbt(levelDatCopy.release());
    cache_.clear();
    return result;
}
