#ifndef BEDROCKMAP_IO_PRIVILEGEDVFS_H
#define BEDROCKMAP_IO_PRIVILEGEDVFS_H

#include "io/vfs.h"

#ifdef Q_OS_ANDROID
namespace io {
    /// Local paths reached through the Shizuku file service. The service
    /// passes descriptors back, so reads and writes here and in PrivilegedEnv
    /// use ordinary POSIX I/O in this process.
    class PrivilegedVfsBackend final : public Vfs {
       public:
        /// True when an authorized service is connected. Blocks while binding,
        /// and always returns false on Android's main looper thread.
        [[nodiscard]] static bool available();
        /// Mode, uid and gid of a path, or of its parent when missing, for
        /// permission diagnostics. Worker thread only.
        [[nodiscard]] static QString describeAccess(const QString& path);

        [[nodiscard]] OpenReadResult openRead(const QUrl& url) const override;
        [[nodiscard]] QString writeStream(const QUrl& url, const StreamWriter& writer, const WriteOptions& options = {}) const override;
        [[nodiscard]] QString displayName(const QUrl& url) const override;
        [[nodiscard]] StatResult stat(const QUrl& url) const override;
        [[nodiscard]] ListResult list(const QUrl& url) const override;
        [[nodiscard]] TreeStatsResult treeStats(const QUrl& directory) const override;
        [[nodiscard]] QString makeDirectory(const QUrl& url, bool recursive = true) const override;
        [[nodiscard]] QString remove(const QUrl& url, bool recursive = false) const override;
        [[nodiscard]] QString rename(const QUrl& from, const QUrl& to) const override;
        [[nodiscard]] NativeFileResult openNative(const QUrl& url, NativeOpen flags, int mode = 0644) const override;
    };
}  // namespace io
#endif

#endif  // BEDROCKMAP_IO_PRIVILEGEDVFS_H
