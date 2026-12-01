#ifndef BEDROCKMAP_IO_LOCALENV_H
#define BEDROCKMAP_IO_LOCALENV_H

#include <leveldb/env.h>

#include <atomic>
#include <string>

#ifdef _WIN32
#include <cstdint>
#include <vector>
#endif

namespace io {
    /// LevelDB Env used for one world directory. Implementations record whether
    /// a failure was caused by missing write access to the world files.
    class WorldFileEnv : public leveldb::EnvWrapper {
       public:
        using EnvWrapper::EnvWrapper;
        [[nodiscard]] virtual bool writeAccessDenied() const = 0;
    };

    /// Native LevelDB Env for directly accessible worlds. It translates UTF-8
    /// paths on Windows and records write failures on every platform.
    class LocalEnv final : public WorldFileEnv {
       public:
        LocalEnv();
        [[nodiscard]] bool writeAccessDenied() const override { return write_access_denied_.load(); }

        leveldb::Status NewWritableFile(const std::string& path, leveldb::WritableFile** result) override;
        leveldb::Status NewAppendableFile(const std::string& path, leveldb::WritableFile** result) override;
        leveldb::Status LockFile(const std::string& path, leveldb::FileLock** lock) override;
        leveldb::Status NewLogger(const std::string& path, leveldb::Logger** result) override;

#ifdef _WIN32
        leveldb::Status NewSequentialFile(const std::string& path, leveldb::SequentialFile** result) override;
        leveldb::Status NewRandomAccessFile(const std::string& path, leveldb::RandomAccessFile** result) override;
        bool FileExists(const std::string& path) override;
        leveldb::Status GetChildren(const std::string& path, std::vector<std::string>* result) override;
        leveldb::Status RemoveFile(const std::string& path) override;
        leveldb::Status CreateDir(const std::string& path) override;
        leveldb::Status RemoveDir(const std::string& path) override;
        leveldb::Status GetFileSize(const std::string& path, std::uint64_t* size) override;
        leveldb::Status RenameFile(const std::string& from, const std::string& to) override;
#endif

       private:
        leveldb::Status checkLocalWrite(const std::string& path, const leveldb::Status& status);
        std::atomic_bool write_access_denied_{false};
    };
}  // namespace io

#endif  // BEDROCKMAP_IO_LOCALENV_H
