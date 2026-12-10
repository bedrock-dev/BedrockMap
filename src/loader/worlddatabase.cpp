#include "loader/worlddatabase.h"

#include <QCoreApplication>

#include "base/config.h"
#include "io/worldenvrouter.h"
#include "loader/leveldbxor.h"

namespace world_database {
    XorSettings XorSettings::current() { return {setting::current().leveldbXorMode, setting::current().leveldbXorKey.toStdString()}; }

    OpenError open(const QString& world_path, const XorSettings& xor_settings, const Opener& open) {
        if (world_path.isEmpty()) return OpenError::PathUnavailable;
        auto env = io::makeWorldEnv(world_path);
        if (!env) return OpenError::AccessUnavailable;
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
