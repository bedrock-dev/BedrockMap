#include "io/privilegedenv.h"

#ifdef Q_OS_ANDROID
#include <fcntl.h>
#include <unistd.h>

#include <QFileInfo>
#include <QString>
#include <QUrl>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <set>

#include "loguru/loguru.hpp"

namespace io {
    namespace {
        QUrl urlOf(const std::string& path) { return QUrl::fromLocalFile(QString::fromStdString(path)); }

        leveldb::Status errnoStatus(const std::string& context, int error) {
            if (error == ENOENT) return leveldb::Status::NotFound(context, std::strerror(error));
            return leveldb::Status::IOError(context, std::strerror(error));
        }

        leveldb::Status vfsStatus(const std::string& context, const QString& error) {
            if (error.isEmpty()) return leveldb::Status::OK();
            return leveldb::Status::IOError(context, error.toStdString());
        }

        class DescriptorSequentialFile final : public leveldb::SequentialFile {
           public:
            DescriptorSequentialFile(std::string path, int descriptor) : path_(std::move(path)), descriptor_(descriptor) {}
            ~DescriptorSequentialFile() override { ::close(descriptor_); }

            leveldb::Status Read(size_t n, leveldb::Slice* result, char* scratch) override {
                while (true) {
                    const ::ssize_t count = ::read(descriptor_, scratch, n);
                    if (count >= 0) {
                        *result = leveldb::Slice(scratch, static_cast<size_t>(count));
                        return leveldb::Status::OK();
                    }
                    if (errno != EINTR) {
                        *result = leveldb::Slice(scratch, 0);
                        return errnoStatus(path_, errno);
                    }
                }
            }

            leveldb::Status Skip(uint64_t n) override {
                if (::lseek(descriptor_, static_cast<off_t>(n), SEEK_CUR) == static_cast<off_t>(-1)) return errnoStatus(path_, errno);
                return leveldb::Status::OK();
            }

           private:
            const std::string path_;
            const int descriptor_;
        };

        class DescriptorRandomAccessFile final : public leveldb::RandomAccessFile {
           public:
            DescriptorRandomAccessFile(std::string path, int descriptor) : path_(std::move(path)), descriptor_(descriptor) {}
            ~DescriptorRandomAccessFile() override { ::close(descriptor_); }

            leveldb::Status Read(uint64_t offset, size_t n, leveldb::Slice* result, char* scratch) const override {
                while (true) {
                    const ::ssize_t count = ::pread(descriptor_, scratch, n, static_cast<off_t>(offset));
                    if (count >= 0) {
                        *result = leveldb::Slice(scratch, static_cast<size_t>(count));
                        return leveldb::Status::OK();
                    }
                    if (errno != EINTR) {
                        *result = leveldb::Slice(scratch, 0);
                        return errnoStatus(path_, errno);
                    }
                }
            }

           private:
            const std::string path_;
            const int descriptor_;
        };

        /// Buffered like LevelDB's POSIX writable file. Syncing a MANIFEST also
        /// syncs its directory so a new manifest survives a crash.
        class DescriptorWritableFile final : public leveldb::WritableFile {
           public:
            DescriptorWritableFile(std::string path, int descriptor) : path_(std::move(path)), descriptor_(descriptor) {}
            ~DescriptorWritableFile() override {
                if (descriptor_ >= 0) static_cast<void>(Close());
            }

            leveldb::Status Append(const leveldb::Slice& data) override {
                const char* source = data.data();
                size_t remaining = data.size();
                const size_t copied = std::min(remaining, kBufferSize - buffered_);
                std::memcpy(buffer_ + buffered_, source, copied);
                source += copied;
                remaining -= copied;
                buffered_ += copied;
                if (remaining == 0) return leveldb::Status::OK();

                if (auto status = flushBuffer(); !status.ok()) return status;
                // Small writes are buffered; large ones go straight to the file.
                if (remaining < kBufferSize) {
                    std::memcpy(buffer_, source, remaining);
                    buffered_ = remaining;
                    return leveldb::Status::OK();
                }
                return writeAll(source, remaining);
            }

            leveldb::Status Close() override {
                leveldb::Status status = flushBuffer();
                if (::close(descriptor_) != 0 && status.ok()) status = errnoStatus(path_, errno);
                descriptor_ = -1;
                return status;
            }

            leveldb::Status Flush() override { return flushBuffer(); }

            leveldb::Status Sync() override {
                if (auto status = syncDirectoryIfManifest(); !status.ok()) return status;
                if (auto status = flushBuffer(); !status.ok()) return status;
                if (::fdatasync(descriptor_) != 0) return errnoStatus(path_, errno);
                return leveldb::Status::OK();
            }

           private:
            static constexpr size_t kBufferSize = 65536;

            leveldb::Status flushBuffer() {
                const leveldb::Status status = writeAll(buffer_, buffered_);
                buffered_ = 0;
                return status;
            }

            leveldb::Status writeAll(const char* data, size_t size) {
                while (size > 0) {
                    const ::ssize_t count = ::write(descriptor_, data, size);
                    if (count < 0) {
                        if (errno == EINTR) continue;
                        return errnoStatus(path_, errno);
                    }
                    data += count;
                    size -= static_cast<size_t>(count);
                }
                return leveldb::Status::OK();
            }

            leveldb::Status syncDirectoryIfManifest() {
                const QFileInfo file(QString::fromStdString(path_));
                if (!file.fileName().startsWith(QStringLiteral("MANIFEST"))) return leveldb::Status::OK();
                const std::string directory = file.path().toStdString();
                const auto opened = PrivilegedVfsBackend{}.openNative(urlOf(directory), NativeOpen::Read);
                if (!opened.ok()) return leveldb::Status::IOError(directory, opened.error.toStdString());
                leveldb::Status status;
                if (::fsync(opened.descriptor) != 0) status = errnoStatus(directory, errno);
                ::close(opened.descriptor);
                return status;
            }

            const std::string path_;
            int descriptor_;
            char buffer_[kBufferSize];
            size_t buffered_{0};
        };

        class DescriptorFileLock final : public leveldb::FileLock {
           public:
            DescriptorFileLock(std::string path, int descriptor) : path(std::move(path)), descriptor(descriptor) {}
            const std::string path;
            const int descriptor;
        };

        /// fcntl locks never exclude other descriptors in the same process, so
        /// held paths are tracked process-wide, shared by every PrivilegedEnv.
        class LockTable {
           public:
            static bool insert(const std::string& path) {
                const std::lock_guard guard(mutex());
                return paths().insert(path).second;
            }
            static void erase(const std::string& path) {
                const std::lock_guard guard(mutex());
                paths().erase(path);
            }

           private:
            static std::mutex& mutex() {
                static std::mutex instance;
                return instance;
            }
            static std::set<std::string>& paths() {
                static std::set<std::string> instance;
                return instance;
            }
        };

        bool lockDescriptor(int descriptor, bool lock) {
            struct ::flock info{};
            info.l_type = static_cast<short>(lock ? F_WRLCK : F_UNLCK);
            info.l_whence = SEEK_SET;
            return ::fcntl(descriptor, F_SETLK, &info) == 0;
        }
    }  // namespace

    PrivilegedEnv::PrivilegedEnv() : WorldFileEnv(leveldb::Env::Default()) {}

    leveldb::Status PrivilegedEnv::openFile(const std::string& path, NativeOpen flags, int* descriptor) {
        const auto opened = files_.openNative(urlOf(path), flags, 0660);
        if (opened.ok()) {
            *descriptor = opened.descriptor;
            return leveldb::Status::OK();
        }
        const int error = opened.errorCode;
        if (hasFlag(flags, NativeOpen::Write) && (error == EACCES || error == EPERM || error == EROFS)) {
            // Log the details once; LevelDB fails the open on the first denial.
            if (!write_access_denied_.exchange(true)) {
                const QString detail = PrivilegedVfsBackend::describeAccess(QString::fromStdString(path));
                LOG_F(WARNING, "Privileged write denied (%s): %s", std::strerror(error), detail.toStdString().c_str());
            }
        }
        if (error > 0) return errnoStatus(path, error);
        return leveldb::Status::IOError(path, opened.error.toStdString());
    }

    leveldb::Status PrivilegedEnv::NewSequentialFile(const std::string& path, leveldb::SequentialFile** result) {
        *result = nullptr;
        int descriptor = -1;
        if (auto status = openFile(path, NativeOpen::Read, &descriptor); !status.ok()) return status;
        *result = new DescriptorSequentialFile(path, descriptor);
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::NewRandomAccessFile(const std::string& path, leveldb::RandomAccessFile** result) {
        *result = nullptr;
        int descriptor = -1;
        if (auto status = openFile(path, NativeOpen::Read, &descriptor); !status.ok()) return status;
        *result = new DescriptorRandomAccessFile(path, descriptor);
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::NewWritableFile(const std::string& path, leveldb::WritableFile** result) {
        *result = nullptr;
        int descriptor = -1;
        const auto flags = NativeOpen::Write | NativeOpen::Create | NativeOpen::Truncate;
        if (auto status = openFile(path, flags, &descriptor); !status.ok()) return status;
        *result = new DescriptorWritableFile(path, descriptor);
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::NewAppendableFile(const std::string& path, leveldb::WritableFile** result) {
        *result = nullptr;
        int descriptor = -1;
        const auto flags = NativeOpen::Write | NativeOpen::Create | NativeOpen::Append;
        if (auto status = openFile(path, flags, &descriptor); !status.ok()) return status;
        *result = new DescriptorWritableFile(path, descriptor);
        return leveldb::Status::OK();
    }

    bool PrivilegedEnv::FileExists(const std::string& path) {
        const auto status = files_.stat(urlOf(path));
        return status.ok() && status.info.exists;
    }

    leveldb::Status PrivilegedEnv::GetChildren(const std::string& path, std::vector<std::string>* result) {
        result->clear();
        const auto entries = files_.list(urlOf(path));
        if (!entries.ok()) return vfsStatus(path, entries.error);
        result->reserve(static_cast<size_t>(entries.names.size()));
        for (const auto& name : entries.names) result->push_back(name.toStdString());
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::RemoveFile(const std::string& path) { return vfsStatus(path, files_.remove(urlOf(path))); }

    leveldb::Status PrivilegedEnv::CreateDir(const std::string& path) { return vfsStatus(path, files_.makeDirectory(urlOf(path), false)); }

    leveldb::Status PrivilegedEnv::RemoveDir(const std::string& path) { return vfsStatus(path, files_.remove(urlOf(path))); }

    leveldb::Status PrivilegedEnv::GetFileSize(const std::string& path, std::uint64_t* size) {
        *size = 0;
        const auto status = files_.stat(urlOf(path));
        if (!status.ok()) return vfsStatus(path, status.error);
        if (!status.info.exists) return leveldb::Status::NotFound(path, "No such file");
        *size = status.info.size;
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::RenameFile(const std::string& from, const std::string& to) {
        return vfsStatus(from, files_.rename(urlOf(from), urlOf(to)));
    }

    leveldb::Status PrivilegedEnv::LockFile(const std::string& path, leveldb::FileLock** lock) {
        *lock = nullptr;
        if (!LockTable::insert(path)) return leveldb::Status::IOError("lock " + path, "already held by process");
        int descriptor = -1;
        if (auto status = openFile(path, NativeOpen::Read | NativeOpen::Write | NativeOpen::Create, &descriptor); !status.ok()) {
            LockTable::erase(path);
            return status;
        }
        if (!lockDescriptor(descriptor, true)) {
            const int error = errno;
            ::close(descriptor);
            LockTable::erase(path);
            return errnoStatus("lock " + path, error);
        }
        *lock = new DescriptorFileLock(path, descriptor);
        return leveldb::Status::OK();
    }

    leveldb::Status PrivilegedEnv::UnlockFile(leveldb::FileLock* lock) {
        auto* held = static_cast<DescriptorFileLock*>(lock);
        leveldb::Status status;
        if (!lockDescriptor(held->descriptor, false)) status = errnoStatus("unlock " + held->path, errno);
        ::close(held->descriptor);
        LockTable::erase(held->path);
        delete held;
        return status;
    }

    leveldb::Status PrivilegedEnv::NewLogger(const std::string& path, leveldb::Logger** result) {
        *result = nullptr;
        return leveldb::Status::NotSupported(path, "LevelDB info log is disabled for privileged worlds");
    }
}  // namespace io
#endif
