#ifndef BEDROCKMAP_TESTWORLD_H
#define BEDROCKMAP_TESTWORLD_H

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "bedrock_key.h"

namespace bl::nbt {
    class compound_tag;
}
namespace bl {
    class raw_chunk;
}
namespace leveldb {
    class DB;
}

namespace testsupport {
    /// Builds the archive once per test executable in a temporary directory.
    [[nodiscard]] QString fixtureWorldArchive(QString* error = nullptr);

    /// Builds a fixture key with the requested dimension spelling. An empty dimension omits the segment.
    [[nodiscard]] std::string makeVillageKey(std::string_view uuid, std::string_view type, std::string_view dimension = {});
}

/// Creates a real temporary Bedrock world with a valid level.dat and LevelDB.
/// Tests call close() before opening the world through WorldSession.
class TestWorld {
   public:
    explicit TestWorld(QString levelName = QStringLiteral("Test World"));
    ~TestWorld();

    TestWorld(const TestWorld&) = delete;
    TestWorld& operator=(const TestWorld&) = delete;

    [[nodiscard]] bool valid() const;
    [[nodiscard]] QString path() const;
    [[nodiscard]] QString lastError() const { return last_error_; }

    bool putRaw(std::string_view key, std::string_view value);
    bool putNbt(std::string_view key, const bl::nbt::compound_tag& root);
    bool putStructure(std::string_view name, const QByteArray& raw);
    bool putChunkKey(const bl::chunk_pos& position, bl::chunk_key::key_type type = bl::chunk_key::VersionNew);
    bool putChunk(const bl::raw_chunk& chunk);
    bool generateDefaultChunks(std::uint32_t seed = 20261212);
    bool close();

   private:
    bool writeLevelDat(const QString& levelName);
    bool openDatabase();
    bool put(std::string_view key, std::string_view value);
    void setError(const QString& error);

    QTemporaryDir directory_;
    std::unique_ptr<leveldb::DB> database_;
    QString last_error_;
};

/// Deterministic uneven terrain for block-operation tests. It intentionally
/// includes negative Y, mixed block names, multiple layers and non-square
/// chunk coordinates.
[[nodiscard]] bl::raw_chunk makeProceduralChunk(const bl::chunk_pos& position, std::uint32_t seed = 20261212);

#endif  // BEDROCKMAP_TESTWORLD_H
