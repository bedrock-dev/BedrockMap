#include "io/vfs.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <exception>
#include <utility>

#include "io/browservfs.h"
#include "io/privilegedvfs.h"

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#endif

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace io {
    namespace {
        QString unsupported() { return QCoreApplication::translate("Vfs", "This operation is not supported for this location."); }

#ifndef Q_OS_WIN
        QString errnoText(int error) { return QString::fromLocal8Bit(std::strerror(error)); }
#endif

        template <typename Callback>
        QString guarded(const Callback& callback, const char* failure) {
            try {
                return callback();
            } catch (const std::exception& error) {
                return QString::fromUtf8(error.what());
            } catch (...) {
                return QCoreApplication::translate("Vfs", failure);
            }
        }

        QString cleanResolvedPath(QString path) {
            if (path.isEmpty()) return {};
            path = QDir::fromNativeSeparators(path);
            return QDir::cleanPath(path);
        }

#ifdef Q_OS_ANDROID
        struct AndroidAppIdentity {
            QString package;
            QString appData;
            QString canonicalAppData;
        };

        const AndroidAppIdentity& androidAppIdentity() {
            static const AndroidAppIdentity identity = [] {
                AndroidAppIdentity result;
                const QJniObject context(QNativeInterface::QAndroidApplication::context());
                if (context.isValid()) {
                    result.package = context.callObjectMethod<jstring>("getPackageName").toString();
                    QJniEnvironment env;
                    env.checkAndClearExceptions();
                }
                result.appData = QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
                result.canonicalAppData = QFileInfo(result.appData).canonicalFilePath();
                return result;
            }();
            return identity;
        }

        bool isInside(const QString& path, const QString& root) {
            return !root.isEmpty() && (path == root || path.startsWith(root + QLatin1Char('/')));
        }
#endif

        class VfsRouter final : public Vfs {
           public:
            OpenReadResult openRead(const QUrl& url) const override { return backend(url).openRead(url); }
            ReadResult readAll(const QUrl& url, qint64 max_bytes) const override { return backend(url).readAll(url, max_bytes); }
            QString readStream(const QUrl& url, const StreamReader& reader) const override { return backend(url).readStream(url, reader); }
            QString writeStream(const QUrl& url, const StreamWriter& writer, const WriteOptions& options) const override {
                return backend(url).writeStream(url, writer, options);
            }
            QString displayName(const QUrl& url) const override { return backend(url).displayName(url); }
            bool requiresSaveAs(const QUrl& url) const override { return backend(url).requiresSaveAs(url); }
            QString copyDirectory(const QUrl& source, const QUrl& destination) const override {
                // Any listable source (local, Shizuku, SAF tree) into a local directory.
                // Shizuku can read some worlds it cannot write, e.g. 2750 directories.
                const QString target = resolveLocalPath(destination);
                if (target.isEmpty()) return QCoreApplication::translate("Vfs", "Cannot copy directories between these storage locations.");
                return copyTree(backend(source), source, backend(destination), target, 0);
            }
            QString resolveNativeDirectory(const QUrl& source) const override { return backend(source).resolveNativeDirectory(source); }
            StatResult stat(const QUrl& url) const override { return backend(url).stat(url); }
            ListResult list(const QUrl& url) const override { return backend(url).list(url); }
            EntriesResult entries(const QUrl& directory) const override { return backend(directory).entries(directory); }
            TreeStatsResult treeStats(const QUrl& directory) const override { return backend(directory).treeStats(directory); }
            QString makeDirectory(const QUrl& url, bool recursive) const override { return backend(url).makeDirectory(url, recursive); }
            QString remove(const QUrl& url, bool recursive) const override { return backend(url).remove(url, recursive); }
            QString rename(const QUrl& from, const QUrl& to) const override {
                const Vfs& source = backend(from);
                if (&source != &backend(to)) return QCoreApplication::translate("Vfs", "Cannot move files between storage locations.");
                return source.rename(from, to);
            }
            NativeFileResult openNative(const QUrl& url, NativeOpen flags, int mode) const override {
                return backend(url).openNative(url, flags, mode);
            }

           private:
            /// Child URLs come from `from`, so the whole tree stays on one backend.
            static QString copyTree(const Vfs& from, const QUrl& source, const Vfs& to, const QString& destination, int depth) {
                if (depth > 64) return QCoreApplication::translate("Vfs", "Directory nesting is too deep.");
                // Callers copy into a new directory, and listed names are unique.
                if (const QString error = to.makeDirectory(QUrl::fromLocalFile(destination), false); !error.isEmpty()) return error;
                const auto listed = from.entries(source);
                if (!listed.ok()) return listed.error;
                for (const auto& entry : listed.entries) {
                    const QString& name = entry.name;
                    if (name.isEmpty() || name == QStringLiteral(".") || name == QStringLiteral("..") || name.contains(QLatin1Char('/')) ||
                        name.contains(QLatin1Char('\\')) || name.contains(QChar::Null))
                        return QCoreApplication::translate("Vfs", "Invalid file name: %1").arg(name);
                    const QString target = destination + QLatin1Char('/') + name;
                    // Links could point outside the world; worlds never contain them.
                    if (!entry.info.exists || entry.info.isLink) continue;
                    if (entry.info.isDirectory) {
                        if (const QString error = copyTree(from, entry.url, to, target, depth + 1); !error.isEmpty()) return error;
                        continue;
                    }
                    if (!entry.info.isFile) continue;
                    auto opened = from.openRead(entry.url);
                    if (!opened.ok()) return QStringLiteral("%1: %2").arg(name, opened.error);
                    QFile* input = opened.file.get();
                    const QString error = to.writeStream(QUrl::fromLocalFile(target), [input](QIODevice& output) -> QString {
                        QByteArray buffer(256 * 1024, Qt::Uninitialized);
                        for (;;) {
                            const qint64 count = input->read(buffer.data(), buffer.size());
                            if (count < 0) return input->errorString();
                            if (count == 0) return {};
                            if (output.write(buffer.constData(), count) != count) return output.errorString();
                        }
                    });
                    if (!error.isEmpty()) return QStringLiteral("%1: %2").arg(name, error);
                }
                return {};
            }

            const Vfs& backend(const QUrl& url) const {
#ifdef Q_OS_WASM
                if (browser_.supports(url)) return browser_;
#endif
                if (const QString path = resolveLocalPath(url); !path.isEmpty()) {
#ifdef Q_OS_ANDROID
                    // Route by path policy rather than probing local access:
                    // Android/data can look accessible but list as empty.
                    if (localAccess(path) == LocalAccess::Privileged) return privileged_;
#endif
                    return local_;
                }
#ifdef Q_OS_ANDROID
                if (saf_tree_.supports(url)) return saf_tree_;
#endif
                return content_;
            }

#ifdef Q_OS_WASM
            BrowserVfsBackend browser_;
#endif
#ifdef Q_OS_ANDROID
            PrivilegedVfsBackend privileged_;
#endif
            LocalVfsBackend local_;
            ContentDocumentVfsBackend content_;
#ifdef Q_OS_ANDROID
            SafTreeVfsBackend saf_tree_;
#endif
        };
    }  // namespace

    ReadResult Vfs::readAll(const QUrl& url, qint64 max_bytes) const {
        auto opened = openRead(url);
        if (!opened.ok()) return {{}, opened.error};
        if (max_bytes >= 0 && !opened.file->isSequential() && opened.file->size() > max_bytes)
            return {{}, QCoreApplication::translate("Vfs", "The file is too large.")};
        const QByteArray data = max_bytes >= 0 ? opened.file->read(max_bytes + 1) : opened.file->readAll();
        if (opened.file->error() != QFileDevice::NoError) return {{}, opened.file->errorString()};
        if (max_bytes >= 0 && data.size() > max_bytes) return {{}, QCoreApplication::translate("Vfs", "The file is too large.")};
        return {data, {}};
    }

    QString Vfs::readStream(const QUrl& url, const StreamReader& reader) const {
        if (!reader) return QCoreApplication::translate("Vfs", "No file reader was provided.");
        auto opened = openRead(url);
        if (!opened.ok()) return opened.error;
        return guarded([&] { return reader(*opened.file); }, "The file reader failed.");
    }

    QString Vfs::copyDirectory(const QUrl&, const QUrl&) const {
        return QCoreApplication::translate("Vfs", "Directory copy is not supported for this URI.");
    }
    QString Vfs::resolveNativeDirectory(const QUrl&) const { return {}; }
    StatResult Vfs::stat(const QUrl&) const { return {{}, unsupported()}; }
    ListResult Vfs::list(const QUrl&) const { return {{}, unsupported()}; }

    EntriesResult Vfs::entries(const QUrl& directory) const {
        const QString path = resolveLocalPath(directory);
        if (path.isEmpty()) return {{}, unsupported()};
        const auto listed = list(directory);
        if (!listed.ok()) return {{}, listed.error};
        EntriesResult result;
        result.entries.reserve(static_cast<size_t>(listed.names.size()));
        for (const auto& name : listed.names) {
            const QUrl child = QUrl::fromLocalFile(path + QLatin1Char('/') + name);
            const auto info = stat(child);
            if (!info.ok()) return {{}, info.error};
            result.entries.push_back({name, child, info.info});
        }
        return result;
    }

    TreeStatsResult Vfs::treeStats(const QUrl& directory) const {
        std::vector<QUrl> pending{directory};
        TreeStats stats;
        while (!pending.empty()) {
            const QUrl current = pending.back();
            pending.pop_back();
            const auto listed = entries(current);
            if (!listed.ok()) return {{}, listed.error};
            for (const auto& entry : listed.entries) {
                if (!entry.info.exists || entry.info.isLink) continue;
                if (entry.info.isDirectory) {
                    pending.push_back(entry.url);
                } else if (entry.info.isFile) {
                    stats.size += entry.info.size;
                    stats.modified = std::max(stats.modified, entry.info.modified);
                }
            }
        }
        return {stats, {}};
    }
    QString Vfs::makeDirectory(const QUrl&, bool) const { return unsupported(); }
    QString Vfs::remove(const QUrl&, bool) const { return unsupported(); }
    QString Vfs::rename(const QUrl&, const QUrl&) const { return unsupported(); }
    NativeFileResult Vfs::openNative(const QUrl&, NativeOpen, int) const { return {-1, unsupported()}; }

    bool LocalVfsBackend::supports(const QUrl& url) const { return !resolveLocalPath(url).isEmpty(); }

    OpenReadResult LocalVfsBackend::openRead(const QUrl& url) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return {{}, QCoreApplication::translate("Vfs", "The local file path is invalid.")};
        auto file = std::make_unique<QFile>(path);
        if (!file->open(QIODevice::ReadOnly)) return {{}, file->errorString()};
        return {std::move(file), {}};
    }

    QString LocalVfsBackend::writeStream(const QUrl& url, const StreamWriter& writer, const WriteOptions& options) const {
        if (!writer) return QCoreApplication::translate("Vfs", "No file writer was provided.");
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return QCoreApplication::translate("Vfs", "The local file path is invalid.");
        const QFileInfo info(path);
        if (options.createParentDirectories && !QDir().mkpath(info.absolutePath()))
            return QCoreApplication::translate("Vfs", "Could not create the destination directory.");

        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return file.errorString();
        if (const QString error = guarded([&] { return writer(file); }, "The file writer failed."); !error.isEmpty()) {
            file.cancelWriting();
            return error;
        }
        return file.commit() ? QString() : file.errorString();
    }

    QString LocalVfsBackend::displayName(const QUrl& url) const {
        const QString path = resolveLocalPath(url);
        return path.isEmpty() ? QString() : QFileInfo(path).fileName();
    }

    QString LocalVfsBackend::resolveNativeDirectory(const QUrl& source) const {
        const QString path = resolveLocalPath(source);
        return !path.isEmpty() && QFileInfo(path).isDir() ? path : QString{};
    }

    StatResult LocalVfsBackend::stat(const QUrl& url) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return {{}, QCoreApplication::translate("Vfs", "The local file path is invalid.")};
#ifdef Q_OS_WIN
        const QFileInfo file(path);
        if (!file.exists() && !file.isSymLink() && !file.isJunction()) return {};
        FileInfo info;
        info.exists = true;
        info.isLink = file.isSymLink() || file.isJunction();
        info.isFile = !info.isLink && file.isFile();
        info.isDirectory = !info.isLink && file.isDir();
        info.size = info.isFile ? static_cast<std::uint64_t>(std::max<qint64>(0, file.size())) : 0;
        info.modified = file.lastModified().toSecsSinceEpoch();
        return {info, {}};
#else
        struct ::stat status{};
        if (::lstat(QFile::encodeName(path).constData(), &status) != 0) {
            const int error = errno;
            if (error == ENOENT || error == ENOTDIR) return {};
            return {{}, errnoText(error)};
        }
        FileInfo info;
        info.exists = true;
        info.isFile = S_ISREG(status.st_mode);
        info.isDirectory = S_ISDIR(status.st_mode);
        info.isLink = S_ISLNK(status.st_mode);
        info.size = info.isFile ? static_cast<std::uint64_t>(status.st_size) : 0;
        info.modified = static_cast<std::int64_t>(status.st_mtime);
        return {info, {}};
#endif
    }

    ListResult LocalVfsBackend::list(const QUrl& url) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return {{}, QCoreApplication::translate("Vfs", "The local file path is invalid.")};
        ListResult result;
#ifdef Q_OS_WIN
        const QDir directory(path);
        if (!directory.exists() || !directory.isReadable()) return {{}, QCoreApplication::translate("Vfs", "Directory unavailable.")};
        result.names = directory.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
#else
        DIR* directory = ::opendir(QFile::encodeName(path).constData());
        if (!directory) return {{}, errnoText(errno)};
        errno = 0;
        while (const dirent* entry = ::readdir(directory)) {
            const QString name = QFile::decodeName(entry->d_name);
            if (name != QStringLiteral(".") && name != QStringLiteral("..")) result.names.push_back(name);
            errno = 0;
        }
        const int error = errno;
        ::closedir(directory);
        if (error != 0) return {{}, errnoText(error)};
        result.names.sort();
#endif
        return result;
    }

    TreeStatsResult LocalVfsBackend::treeStats(const QUrl& directory) const {
        const QString path = resolveLocalPath(directory);
        if (path.isEmpty()) return {{}, QCoreApplication::translate("Vfs", "The local file path is invalid.")};
        const QFileInfo root(path);
        if (!root.exists() || !root.isDir()) return {{}, QCoreApplication::translate("Vfs", "Directory unavailable.")};

        TreeStats stats;
        QDirIterator iterator(path, QDir::Files | QDir::NoSymLinks | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            iterator.next();
            const QFileInfo info = iterator.fileInfo();
            if (!info.exists() || !info.isFile() || info.isSymLink()) continue;
            stats.size += static_cast<std::uint64_t>(std::max<qint64>(0, info.size()));
            stats.modified = std::max(stats.modified, static_cast<std::int64_t>(info.lastModified().toSecsSinceEpoch()));
        }
        return {stats, {}};
    }

    QString LocalVfsBackend::makeDirectory(const QUrl& url, bool recursive) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return QCoreApplication::translate("Vfs", "The local file path is invalid.");
        if (QFileInfo(path).isDir()) return {};
        const bool created = recursive ? QDir().mkpath(path) : QDir().mkdir(path);
        return created ? QString{} : QCoreApplication::translate("Vfs", "Could not create directory: %1").arg(path);
    }

    QString LocalVfsBackend::remove(const QUrl& url, bool recursive) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return QCoreApplication::translate("Vfs", "The local file path is invalid.");
        const QFileInfo info(path);
        if (recursive && info.isDir() && !info.isSymLink() && !info.isJunction()) {
            return QDir(path).removeRecursively() ? QString{}
                                                  : QCoreApplication::translate("Vfs", "Could not remove directory: %1").arg(path);
        }
#ifdef Q_OS_WIN
        const bool directory = info.isDir() && !info.isSymLink() && !info.isJunction();
        const auto native = reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16());
        if (directory ? RemoveDirectoryW(native) : DeleteFileW(native)) return {};
        return QCoreApplication::translate("Vfs", "Could not remove %1 (error %2).").arg(path).arg(GetLastError());
#else
        return ::remove(QFile::encodeName(path).constData()) == 0 ? QString{} : errnoText(errno);
#endif
    }

    QString LocalVfsBackend::rename(const QUrl& from, const QUrl& to) const {
        const QString source = resolveLocalPath(from);
        const QString destination = resolveLocalPath(to);
        if (source.isEmpty() || destination.isEmpty()) return QCoreApplication::translate("Vfs", "The local file path is invalid.");
#ifdef Q_OS_WIN
        if (MoveFileExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(source).utf16()),
                        reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(destination).utf16()),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return {};
        return QCoreApplication::translate("Vfs", "Could not rename %1 (error %2).").arg(source).arg(GetLastError());
#else
        return ::rename(QFile::encodeName(source).constData(), QFile::encodeName(destination).constData()) == 0 ? QString{}
                                                                                                                : errnoText(errno);
#endif
    }

    NativeFileResult LocalVfsBackend::openNative(const QUrl& url, NativeOpen flags, int mode) const {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return {-1, QCoreApplication::translate("Vfs", "The local file path is invalid.")};
        const bool read = hasFlag(flags, NativeOpen::Read);
        const bool write = hasFlag(flags, NativeOpen::Write);
#ifdef Q_OS_WIN
        int native = _O_BINARY | _O_NOINHERIT | (read && write ? _O_RDWR : write ? _O_WRONLY : _O_RDONLY);
        if (hasFlag(flags, NativeOpen::Create)) native |= _O_CREAT;
        if (hasFlag(flags, NativeOpen::Exclusive)) native |= _O_EXCL;
        if (hasFlag(flags, NativeOpen::Truncate)) native |= _O_TRUNC;
        if (hasFlag(flags, NativeOpen::Append)) native |= _O_APPEND;
        Q_UNUSED(mode);
        const int descriptor =
            _wopen(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(path).utf16()), native, _S_IREAD | _S_IWRITE);
        if (descriptor < 0) return {-1, QCoreApplication::translate("Vfs", "Could not open %1.").arg(path)};
        return {descriptor, {}};
#else
        int native = O_CLOEXEC | (read && write ? O_RDWR : write ? O_WRONLY : O_RDONLY);
        if (hasFlag(flags, NativeOpen::Create)) native |= O_CREAT;
        if (hasFlag(flags, NativeOpen::Exclusive)) native |= O_EXCL;
        if (hasFlag(flags, NativeOpen::Truncate)) native |= O_TRUNC;
        if (hasFlag(flags, NativeOpen::Append)) native |= O_APPEND;
        const int descriptor = ::open(QFile::encodeName(path).constData(), native, mode);
        if (descriptor < 0) return {-1, errnoText(errno)};
        return {descriptor, {}};
#endif
    }

    QString resolveLocalPath(const QString& input) {
        if (input.isEmpty()) return {};
        QString path = input;
#ifdef Q_OS_WIN
        const bool drivePath = input.size() >= 2 && input.at(0).isLetter() && input.at(1) == QLatin1Char(':');
#else
        constexpr bool drivePath = false;
#endif
        if (!drivePath) {
            const QUrl url(input);
            if (!url.scheme().isEmpty()) {
                if (!url.isValid() || !url.isLocalFile() || url.hasQuery() || url.hasFragment()) return {};
                path = url.toLocalFile();
            }
        }
        return cleanResolvedPath(std::move(path));
    }

    QString resolveLocalPath(const QUrl& url) {
        if (!url.isValid() || !url.isLocalFile() || url.hasQuery() || url.hasFragment()) return {};
        return cleanResolvedPath(url.toLocalFile());
    }

    QString canonicalLocalPath(const QString& input) {
        const QString path = resolveLocalPath(input);
        if (path.isEmpty()) return {};
        const QFileInfo info(path);
        const QString canonical = info.canonicalFilePath();
        return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
    }

    QString canonicalLocalPath(const QUrl& url) {
        const QString path = resolveLocalPath(url);
        if (path.isEmpty()) return {};
        const QFileInfo info(path);
        const QString canonical = info.canonicalFilePath();
        return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
    }

    bool isPrivilegedPath(const QString& path) {
#ifdef Q_OS_ANDROID
        const QString normalized = QDir::cleanPath(QDir::fromNativeSeparators(path));
        const QStringList parts = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        const auto& self = androidAppIdentity();
        for (qsizetype index = 0; index + 1 < parts.size(); ++index) {
            if (parts[index] != QStringLiteral("Android")) continue;
            if (parts[index + 1] != QStringLiteral("data") && parts[index + 1] != QStringLiteral("obb")) continue;
            // Before scoped storage (API 30) the storage permission reaches
            // every app's directory; requestLegacyExternalStorage covers API 29.
            if (QNativeInterface::QAndroidApplication::sdkVersion() < 30) return false;
            // The app's own external files directory stays ordinary storage.
            return index + 2 >= parts.size() || parts[index + 2] != self.package;
        }
        if (parts.empty() || parts.front() != QStringLiteral("data")) return false;
        if (isInside(normalized, self.appData) || isInside(normalized, self.canonicalAppData)) return false;
        // /data/data/<pkg>, /data/user/<n>/<pkg> and /data/user_de/<n>/<pkg>.
        const qsizetype packageIndex = parts.size() > 1 && parts[1] == QStringLiteral("data") ? 2 : 3;
        const bool userData = parts.size() > 1 && (parts[1] == QStringLiteral("data") || parts[1] == QStringLiteral("user") ||
                                                   parts[1] == QStringLiteral("user_de"));
        return !(userData && packageIndex < parts.size() && !self.package.isEmpty() && parts[packageIndex] == self.package);
#else
        Q_UNUSED(path);
        return false;
#endif
    }

    LocalAccess localAccess(const QString& path) {
#ifdef Q_OS_ANDROID
        if (!isPrivilegedPath(path)) return LocalAccess::Direct;
        return PrivilegedVfsBackend::available() ? LocalAccess::Privileged : LocalAccess::Unavailable;
#else
        Q_UNUSED(path);
        return LocalAccess::Direct;
#endif
    }

    Vfs& fileSystem() {
        static VfsRouter backend;
        return backend;
    }
}  // namespace io
