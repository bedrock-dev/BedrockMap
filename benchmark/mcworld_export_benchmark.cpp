#include "benchmark_commands.h"
#include "benchmark_timer.h"

#include <QtCore/private/qzipwriter_p.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>

#include <charconv>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <system_error>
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

        bool parsePositiveInt(std::string_view text, int& value) {
            int parsed = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
            if (error != std::errc{} || end != text.data() + text.size() || parsed <= 0) return false;
            value = parsed;
            return true;
        }

        bool parseOptions(const std::vector<std::string_view>& arguments, Options& options) {
            if (arguments.empty() || arguments.front() == "--help" || arguments.front() == "-h") return false;
            options.world_path = QString::fromUtf8(arguments.front().data(), qsizetype(arguments.front().size()));

            for (std::size_t index = 1; index < arguments.size(); ++index) {
                const auto option = arguments[index];
                if (option != "--warmup" && option != "--repeat") {
                    std::printf("mcworld-export: unknown option '%.*s'.\n", static_cast<int>(option.size()), option.data());
                    return false;
                }
                if (++index == arguments.size()) {
                    std::printf("mcworld-export: '%.*s' requires a positive integer.\n", static_cast<int>(option.size()),
                                option.data());
                    return false;
                }
                int value = 0;
                if (!parsePositiveInt(arguments[index], value)) {
                    std::printf("mcworld-export: '%.*s' is not a positive integer.\n", static_cast<int>(arguments[index].size()),
                                arguments[index].data());
                    return false;
                }
                if (option == "--warmup")
                    options.timer.warmup_runs = value;
                else
                    options.timer.measured_runs = value;
            }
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

        PackResult packWorld(const std::vector<SourceEntry>& entries, QZipWriter::CompressionPolicy policy,
                             const QString& output_path) {
            QFile::remove(output_path);
            QZipWriter writer(output_path);
            if (!writer.isWritable()) return {QStringLiteral("cannot create benchmark archive"), 0};
            writer.setCompressionPolicy(policy);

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

        struct PolicyResult {
            BenchmarkTiming timing;
            PackResult pack;
        };

        PolicyResult measurePolicy(const char* label, QZipWriter::CompressionPolicy policy,
                                   const std::vector<SourceEntry>& entries, const QString& output_path,
                                   const BenchmarkTimerOptions& timer_options) {
            const BenchmarkTimer timer(timer_options);
            PackResult pack;
            const auto timing = timer.measure(label, [&] {
                pack = packWorld(entries, policy, output_path);
                if (!pack.error.isEmpty()) throw std::runtime_error(pack.error.toStdString());
            });
            return {timing, pack};
        }
    }  // namespace

    int runMcworldExport(const std::vector<std::string_view>& arguments) {
        Options options;
        if (!parseOptions(arguments, options)) {
            std::printf("Usage: BedrockMapBenchmark mcworld-export <world-path> [--warmup N] [--repeat N]\n");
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

        std::printf("\n== mcworld ZIP compression ==\n");
        std::printf("world: %s\n", options.world_path.toUtf8().constData());
        std::printf("source: %lld files, %.2f MiB\n", static_cast<long long>(entries.size()),
                    static_cast<double>(source_bytes) / 1048576.0);
        std::printf("runs: %d warmup, %d measured\n", options.timer.warmup_runs, options.timer.measured_runs);
        std::printf("Packing only: includes ZIP writes and file reads; excludes VFS destination copying.\n");
        std::fflush(stdout);

        try {
            const auto deflated =
                measurePolicy("always-compress", QZipWriter::AlwaysCompress, entries, output_path, options.timer);
            const auto stored = measurePolicy("never-compress", QZipWriter::NeverCompress, entries, output_path, options.timer);

            const auto print_result = [source_bytes](const PolicyResult& result) {
                const double median_seconds = result.timing.median_ms / 1000.0;
                const double throughput =
                    median_seconds > 0.0 ? static_cast<double>(source_bytes) / 1048576.0 / median_seconds : 0.0;
                std::printf("\n%s\n", result.timing.label.c_str());
                std::printf("wall: min %.2f, median %.2f, mean %.2f, max %.2f ms\n", result.timing.minimum_ms,
                            result.timing.median_ms, result.timing.mean_ms, result.timing.maximum_ms);
                std::printf("source throughput: %.2f MiB/s\n", throughput);
                std::printf("output: %.2f MiB\n", static_cast<double>(result.pack.output_bytes) / 1048576.0);
            };
            print_result(deflated);
            print_result(stored);

            const double speedup = stored.timing.median_ms > 0.0 ? deflated.timing.median_ms / stored.timing.median_ms : 0.0;
            const double size_ratio =
                stored.pack.output_bytes > 0 ? static_cast<double>(deflated.pack.output_bytes) / stored.pack.output_bytes : 0.0;
            std::printf("\nstored speedup: %.2fx; stored output size: %.2fx deflated output\n", speedup, size_ratio);
            return 0;
        } catch (const std::exception& error) {
            std::printf("mcworld-export: %s\n", error.what());
            return 1;
        }
    }
}  // namespace benchmark
