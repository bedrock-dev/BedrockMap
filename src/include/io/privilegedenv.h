#ifndef BEDROCKMAP_IO_PRIVILEGEDENV_H
#define BEDROCKMAP_IO_PRIVILEGEDENV_H

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <atomic>
#include <string>

#include "io/localenv.h"
#include "io/privilegedvfs.h"

namespace io {
    /// LevelDB Env for worlds reached through the Shizuku file service.
    /// The service only opens files and runs directory operations; reads,
    /// writes, syncs and locks use the returned descriptors in this process.
    /// Threads, scheduling and clocks come from the default Env.
    class PrivilegedEnv final : public WorldFileEnv {
       public:
        PrivilegedEnv();
        [[nodiscard]] bool writeAccessDenied() const override { return write_access_denied_.load(); }

        leveldb::Status NewSequentialFile(const std::string& path, leveldb::SequentialFile** result) override;
        leveldb::Status NewRandomAccessFile(const std::string& path, leveldb::RandomAccessFile** result) override;
        leveldb::Status NewWritableFile(const std::string& path, leveldb::WritableFile** result) override;
        leveldb::Status NewAppendableFile(const std::string& path, leveldb::WritableFile** result) override;
        bool FileExists(const std::string& path) override;
        leveldb::Status GetChildren(const std::string& path, std::vector<std::string>* result) override;
        leveldb::Status RemoveFile(const std::string& path) override;
        leveldb::Status CreateDir(const std::string& path) override;
        leveldb::Status RemoveDir(const std::string& path) override;
        leveldb::Status GetFileSize(const std::string& path, std::uint64_t* size) override;
        leveldb::Status RenameFile(const std::string& from, const std::string& to) override;
        leveldb::Status LockFile(const std::string& path, leveldb::FileLock** lock) override;
        leveldb::Status UnlockFile(leveldb::FileLock* lock) override;
        /// LevelDB's diagnostic LOG file is optional; no logger is created.
        leveldb::Status NewLogger(const std::string& path, leveldb::Logger** result) override;

       private:
        leveldb::Status openFile(const std::string& path, NativeOpen flags, int* descriptor);

        PrivilegedVfsBackend files_;
        std::atomic_bool write_access_denied_{false};
    };
}  // namespace io
#endif

#endif  // BEDROCKMAP_IO_PRIVILEGEDENV_H
