#include "loader/worlddatabase.h"

#include <QCoreApplication>
#include <QDir>

#include "base/config.h"
#include "io/vfs.h"
#include "io/worldenvrouter.h"
#include "loader/leveldbxor.h"

namespace {
    [[nodiscard]] bool hasMarketplaceEncryption(const QString& world_path) {
        const auto path = QDir(world_path).filePath(QStringLiteral("db/CURRENT"));
        const auto input = io::fileSystem().openRead(QUrl::fromLocalFile(path));
        if (!input.ok()) return false;
        // The Bedrock encrypted content header stores its little-endian magic at byte 4.
        const QByteArray header = input.file->read(8);
        return header.size() == 8 && header.mid(4) == QByteArrayLiteral("\xfc\xb9\xcf\x9b");
    }
}  // namespace

namespace world_database {
    XorSettings XorSettings::fromSettings(const setting::Settings& settings) {
        return {settings.leveldbXorMode, settings.leveldbXorKey.toStdString()};
    }

    OpenError open(const QString& world_path, const XorSettings& xor_settings, const Opener& open) {
        if (world_path.isEmpty()) return OpenError::PathUnavailable;
        auto env = io::makeWorldEnv(world_path);
        if (!env) return OpenError::AccessUnavailable;
        if (hasMarketplaceEncryption(world_path)) return OpenError::MarketplaceEncrypted;
        const bool use_configured_key = xor_settings.mode != 0 && (xor_settings.mode == 1 || leveldb_xor::isEncrypted(world_path));
        if (open(use_configured_key ? xor_settings.key : std::string{}, env)) return OpenError::None;
        return env->writeAccessDenied() ? OpenError::WriteDenied : OpenError::DatabaseUnavailable;
    }

    QString errorMessage(OpenError error, const QString& name) {
        // Keep the WorldSession context so existing translations still apply.
        switch (error) {
            case OpenError::None:
                return {};
            case OpenError::PathUnavailable:
                return QCoreApplication::translate("WorldSession", "Could not open %1: the world path is not available.").arg(name);
            case OpenError::AccessUnavailable:
                return QCoreApplication::translate("WorldSession", "Could not open %1: this location requires Shizuku access.").arg(name);
            case OpenError::MarketplaceEncrypted:
                return QCoreApplication::translate(
                           "WorldSession", "Could not open %1: worlds encrypted by Minecraft Marketplace content are not supported.")
                    .arg(name);
            case OpenError::WriteDenied:
                return QCoreApplication::translate("WorldSession", "Could not open %1: the world directory is not writable.").arg(name);
            case OpenError::DatabaseUnavailable:
                return QCoreApplication::translate("WorldSession",
                                                   "Could not open %1: the world database is locked by another program or unreadable.")
                    .arg(name);
        }
        return {};
    }
}  // namespace world_database
