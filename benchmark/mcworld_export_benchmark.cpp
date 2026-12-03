#include "benchmark_commands.h"
#include "benchmark_timer.h"

#include <QtCore/private/qzipwriter_p.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace benchmark {
    namespace {
        struct Options {
            QString world_path;
            BenchmarkTimerOptions timer;
        };

        struct SourceEntry {
            QString path;
            QString archive_path;
        };

        struct PackResult {
            QString error;
            qint64 output_bytes{0};
        };

        bool parseOptions(const std::vector<std::string_view>& arguments, Options& options) {
            if (arguments.size() != 1 || arguments.front() == "--help" || arguments.front() == "-h") return false;
            options.world_path = QString::fromUtf8(arguments.front().data(), qsizetype(arguments.front().size()));
            return true;
        }

        std::vector<SourceEntry> collectEntries(const QString& root) {
            std::vector<SourceEntry> entries;
            const QDir world(root);
            QDirIterator iterator(root, QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                                  QDirIterator::Subdirectories);
            while (iterator.hasNext()) {
                iterator.next();
                const QString archive_path = world.relativeFilePath(iterator.filePath());
                if (archive_path == QStringLiteral("db/LOCK") || archive_path == QStringLiteral("db/LOG") ||
                    archive_path == QStringLiteral("db/LOG.old"))
                    continue;
                entries.push_back({iterator.filePath(), archive_path});
            }
            return entries;
        }

        qint64 sourceSize(const std::vector<SourceEntry>& entries) {
            qint64 bytes = 0;
            for (const auto& entry : entries) bytes += QFileInfo(entry.path).size();
            return bytes;
        }

        PackResult packWorld(const std::vector<SourceEntry>& entries, const QString& output_path) {
            QFile::remove(output_path);
            QZipWriter writer(output_path);
            if (!writer.isWritable()) return {QStringLiteral("cannot create benchmark archive"), 0};
            writer.setCompressionPolicy(QZipWriter::NeverCompress);

            for (const auto& entry : entries) {
                QFile input(entry.path);
                if (!input.open(QIODevice::ReadOnly)) return {input.errorString(), 0};
                writer.setCreationPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
                writer.addFile(entry.archive_path, input.readAll());
                if (writer.status() != QZipWriter::NoError || input.error() != QFileDevice::NoError)
                    return {QStringLiteral("ZIP writer failed"), 0};
            }
            writer.close();
            if (writer.status() != QZipWriter::NoError) return {QStringLiteral("ZIP finalization failed"), 0};
            return {{}, QFileInfo(output_path).size()};
        }

    }  // namespace

    int runMcworldExport(const std::vector<std::string_view>& arguments) {
        Options options;
        if (!parseOptions(arguments, options)) {
            std::printf("Usage: BedrockMapBenchmark mcworld-export <world-path>\n");
            return 1;
        }
        if (!QFileInfo(options.world_path).isDir()) {
            std::printf("mcworld-export: world folder does not exist.\n");
            return 1;
        }

        const auto entries = collectEntries(options.world_path);
        if (entries.empty()) {
            std::printf("mcworld-export: world folder contains no files.\n");
            return 1;
        }
        const qint64 source_bytes = sourceSize(entries);
        QTemporaryDir output_dir;
        if (!output_dir.isValid()) {
            std::printf("mcworld-export: cannot create output directory.\n");
            return 1;
        }
        const QString output_path = output_dir.filePath(QStringLiteral("benchmark.mcworld"));

        std::printf("\n== mcworld ZIP export ==\n");
        std::printf("world: %s\n", options.world_path.toUtf8().constData());
        std::printf("source: %lld files, %.2f MiB\n", static_cast<long long>(entries.size()),
                    static_cast<double>(source_bytes) / 1048576.0);
        std::printf("runs: 1 warmup, 3 measured\n");
        std::printf("Production NeverCompress mode: includes ZIP writes and file reads; excludes VFS destination copying.\n");
        std::fflush(stdout);

        try {
            const BenchmarkTimer timer(options.timer);
            PackResult pack;
            const auto timing = timer.measure("mcworld-export", [&] {
                pack = packWorld(entries, output_path);
                if (!pack.error.isEmpty()) throw std::runtime_error(pack.error.toStdString());
            });
            const double median_seconds = timing.median_ms / 1000.0;
            const double throughput =
                median_seconds > 0.0 ? static_cast<double>(source_bytes) / 1048576.0 / median_seconds : 0.0;
            std::printf("wall: min %.2f, median %.2f, mean %.2f, max %.2f ms\n", timing.minimum_ms, timing.median_ms,
                        timing.mean_ms, timing.maximum_ms);
            std::printf("source throughput: %.2f MiB/s\n", throughput);
            std::printf("output: %.2f MiB\n", static_cast<double>(pack.output_bytes) / 1048576.0);
            return 0;
        } catch (const std::exception& error) {
            std::printf("mcworld-export: %s\n", error.what());
            return 1;
        }
    }
}  // namespace benchmark
