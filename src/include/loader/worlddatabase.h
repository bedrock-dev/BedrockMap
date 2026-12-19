#ifndef BEDROCKMAP_WORLDDATABASE_H
#define BEDROCKMAP_WORLDDATABASE_H

#include <QString>
#include <functional>
#include <memory>
#include <string>

namespace setting {
    struct Settings;
}

namespace leveldb {
    class Env;
}

// Opening a world's LevelDB with the user's XOR settings and the platform's
// file Env, shared by every session that reads a world database.
namespace world_database {
    /// Why opening a world database failed; None on success.
    enum class OpenError { None, PathUnavailable, AccessUnavailable, MarketplaceEncrypted, WriteDenied, DatabaseUnavailable };

    /// XOR configuration captured on the GUI thread before work moves to a worker.
    struct XorSettings {
        int mode{0};
        std::string key;

        [[nodiscard]] static XorSettings fromSettings(const setting::Settings& settings);
    };

    using Opener = std::function<bool(const std::string& xor_key, std::shared_ptr<leveldb::Env> env)>;

    /// Builds the world Env, picks the XOR key and calls `open`. Call it from a
    /// worker thread: creating the Env may block.
    [[nodiscard]] OpenError open(const QString& world_path, const XorSettings& xor_settings, const Opener& open);

    /// User-facing description of `error` for the world named `name`.
    [[nodiscard]] QString errorMessage(OpenError error, const QString& name);
}  // namespace world_database

#endif  // BEDROCKMAP_WORLDDATABASE_H
