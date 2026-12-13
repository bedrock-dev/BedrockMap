#include "support/testworld.h"

#include <QDir>
#include <QFile>
#include <QUrl>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <random>
#include <string>

#include "binary_io.h"
#include "chunk.h"
#include "level_dat.h"
#include "leveldb/db.h"
#include "leveldb/options.h"
#include "leveldb/write_batch.h"
#include "loader/leveloperator.h"
#include "nbt.h"
#include "raw_chunk.h"

namespace {
    constexpr std::string_view STRUCTURE_PREFIX = "structuretemplate_mystructure:";
}

QString testsupport::fixtureWorldArchive(QString* error) {
    static const QTemporaryDir directory;
    static const QString archive = directory.filePath(QStringLiteral("generated.mcworld"));
    static const QString message = [] {
        if (!directory.isValid()) return QStringLiteral("Could not create the archive fixture directory.");
        TestWorld world(QStringLiteral("Generated fixture"));
        if (!world.generateDefaultChunks() || !world.close()) return world.lastError();
        return LevelOperator::exportMcworld(world.path(), QUrl::fromLocalFile(archive));
    }();
    if (error) *error = message;
    return message.isEmpty() ? archive : QString{};
}

std::string testsupport::makeVillageKey(std::string_view uuid, std::string_view type, std::string_view dimension) {
    std::string key = "VILLAGE_";
    if (!dimension.empty()) key.append(dimension).push_back('_');
    key.append(uuid).append("_").append(type);
    return key;
}

TestWorld::TestWorld(QString levelName) {
    if (!directory_.isValid()) {
        setError(QStringLiteral("Could not create a temporary world directory."));
        return;
    }
    const QString root = path();
    if (!QDir().mkpath(root)) {
        setError(QStringLiteral("Could not create the temporary world: %1").arg(root));
        return;
    }
    if (!writeLevelDat(levelName) || !openDatabase()) return;
    last_error_.clear();
}

TestWorld::~TestWorld() { close(); }

bool TestWorld::valid() const { return directory_.isValid() && database_ != nullptr; }

QString TestWorld::path() const { return QDir(directory_.path()).filePath(QStringLiteral("world")); }

bool TestWorld::openDatabase() {
    leveldb::Options options;
    options.create_if_missing = true;
    leveldb::DB* opened = nullptr;
    const QString dbPath = QDir(path()).filePath(QStringLiteral("db"));
    const leveldb::Status status = leveldb::DB::Open(options, dbPath.toStdString(), &opened);
    database_.reset(opened);
    if (!status.ok()) {
        setError(QString::fromStdString(status.ToString()));
        return false;
    }
    return true;
}

bool TestWorld::writeLevelDat(const QString& levelName) {
    bl::nbt::compound_tag root("");
    root.put(new bl::nbt::string_tag("LevelName", levelName.toStdString()));
    root.put(new bl::nbt::int_tag("SpawnX", 0));
    root.put(new bl::nbt::int_tag("SpawnY", 64));
    root.put(new bl::nbt::int_tag("SpawnZ", 0));
    root.put(new bl::nbt::int_tag("StorageVersion", 10));

    bl::ClientVersion version;
    version.version = {1, 21, 90, 0, 0};
    auto* compatible = new bl::nbt::list_tag("MinimumCompatibleClientVersion");
    version.write(compatible);
    root.put(compatible);

    const std::string payload = root.serialize();
    QByteArray data(8, '\0');
    qToLittleEndian<quint32>(10, data.data());
    qToLittleEndian<quint32>(static_cast<quint32>(payload.size()), data.data() + 4);
    data.append(payload.data(), static_cast<qsizetype>(payload.size()));

    QFile file(QDir(path()).filePath(QStringLiteral("level.dat")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(file.errorString());
        return false;
    }
    if (file.write(data) != data.size()) {
        setError(file.errorString());
        return false;
    }
    return true;
}

bool TestWorld::putRaw(std::string_view key, std::string_view value) { return put(key, value); }

bool TestWorld::putNbt(std::string_view key, const bl::nbt::compound_tag& root) {
    const std::string serialized = root.serialize();
    return put(key, serialized);
}

bool TestWorld::putStructure(std::string_view name, const QByteArray& raw) {
    std::string key(STRUCTURE_PREFIX);
    if (name.starts_with(STRUCTURE_PREFIX)) {
        key = name;
    } else {
        key.append(name);
    }
    return put(key, std::string_view(raw.constData(), static_cast<std::size_t>(raw.size())));
}

bool TestWorld::putChunkKey(const bl::chunk_pos& position, bl::chunk_key::key_type type) {
    bl::chunk_key key;
    key.type = type;
    key.cp = position;
    const std::string serialized = key.serialize();
    return put(serialized, std::string_view("\0", 1));
}

bool TestWorld::putChunk(const bl::raw_chunk& chunk) {
    if (!database_) {
        setError(QStringLiteral("The test world database is closed."));
        return false;
    }
    bl::raw_chunk copy = chunk;
    leveldb::WriteBatch batch;
    if (!copy.write(batch, false)) {
        setError(QStringLiteral("Could not serialize a generated chunk."));
        return false;
    }
    leveldb::WriteOptions options;
    options.sync = true;
    const leveldb::Status status = database_->Write(options, &batch);
    if (!status.ok()) {
        setError(QString::fromStdString(status.ToString()));
        return false;
    }
    return true;
}

bool TestWorld::generateDefaultChunks(std::uint32_t seed) {
    const std::array positions{
        bl::chunk_pos{-1, -1, 0}, bl::chunk_pos{-1, 0, 0}, bl::chunk_pos{-1, 1, 0},
        bl::chunk_pos{0, -1, 0},  bl::chunk_pos{0, 0, 0},  bl::chunk_pos{0, 1, 0},
        bl::chunk_pos{1, -1, 0},  bl::chunk_pos{1, 0, 0},  bl::chunk_pos{1, 1, 0},
        bl::chunk_pos{-2, 1, 1},  bl::chunk_pos{1, -2, 2},
    };
    for (const auto& position : positions) {
        if (!putChunk(makeProceduralChunk(position, seed))) return false;
    }
    return true;
}

bool TestWorld::put(std::string_view key, std::string_view value) {
    if (!database_) {
        setError(QStringLiteral("The test world database is closed."));
        return false;
    }
    leveldb::WriteOptions options;
    options.sync = true;
    const leveldb::Status status =
        database_->Put(options, leveldb::Slice(key.data(), key.size()), leveldb::Slice(value.data(), value.size()));
    if (!status.ok()) {
        setError(QString::fromStdString(status.ToString()));
        return false;
    }
    return true;
}

bool TestWorld::close() {
    database_.reset();
    return directory_.isValid();
}

void TestWorld::setError(const QString& error) { last_error_ = error; }

bl::raw_chunk makeProceduralChunk(const bl::chunk_pos& position, std::uint32_t seed) {
    bl::chunk chunk(position);
    const std::uint32_t coordinate_seed = seed ^ (static_cast<std::uint32_t>(position.x) * 0x9E3779B9u) ^
                                          (static_cast<std::uint32_t>(position.z) * 0x85EBCA6Bu) ^
                                          (static_cast<std::uint32_t>(position.dim) * 0xC2B2AE35u);
    std::mt19937 random(coordinate_seed);

    bl::nbt::compound_tag stone("");
    stone.put(new bl::nbt::string_tag("name", "minecraft:stone"));
    bl::nbt::compound_tag dirt("");
    dirt.put(new bl::nbt::string_tag("name", "minecraft:dirt"));
    bl::nbt::compound_tag grass("");
    grass.put(new bl::nbt::string_tag("name", "minecraft:grass_block"));
    std::array<std::unique_ptr<bl::nbt::compound_tag>, 16> custom_blocks;
    for (std::size_t index = 0; index < custom_blocks.size(); ++index) {
        auto block = std::make_unique<bl::nbt::compound_tag>("");
        block->put(new bl::nbt::string_tag("name", "bedrockmap:test_" + std::to_string(random()) + "_" + std::to_string(index)));
        custom_blocks[index] = std::move(block);
    }

    const int min_y = bl::dimension_min_y(position.dim);
    std::array<int16_t, 256> heights{};
    for (int x = 0; x < 16; ++x) {
        for (int z = 0; z < 16; ++z) {
            const int top = min_y + 32 + static_cast<int>(random() % 96);
            heights[x + z * 16] = static_cast<int16_t>(top - min_y);
            for (int y = min_y; y < top - 3; ++y) {
                const auto roll = random();
                if (y > min_y && roll % 19 == 0) continue;
                const auto* block = roll % 4 == 0 ? custom_blocks[(roll / 4) % custom_blocks.size()].get() : &stone;
                chunk.set_block(x, y, z, block);
            }
            for (int y = top - 3; y < top; ++y) chunk.set_block(x, y, z, &dirt);
            chunk.set_block(x, top, z, &grass);
            if ((x + z + coordinate_seed) % 5 == 0) {
                chunk.set_block(x, top, z, custom_blocks[random() % custom_blocks.size()].get(), 1);
            }
        }
    }
    auto raw = chunk.serialize();
    std::string biome_data;
    for (const auto height : heights) bl::binary::append_i16_le(biome_data, height);
    const int biome_subchunks = position.dim == 0 ? 24 : (position.dim == 1 ? 8 : 16);
    for (int index = 0; index < biome_subchunks; ++index) {
        // A uniform biome subchunk stores a zero-width header and one palette entry.
        biome_data.push_back('\0');
        bl::binary::append_i32_le(biome_data, bl::biome::desert);
    }
    raw.set_normal(bl::chunk_key::Data3D, biome_data);
    return raw;
}
