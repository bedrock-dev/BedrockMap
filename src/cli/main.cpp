#include <CLI11.hpp>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QSet>
#include <QTextStream>
#include <QTimer>
#include <QtConcurrentRun>
#include <climits>

#include "base/config.h"
#include "export/mapexporter.h"
#include "io/mapexportconfig.h"
#include "io/vfs.h"
#include "loader/asynclevelloader.h"
#include "loader/worlddatabase.h"

namespace {
    struct ExportOptions {
        std::string path, stylePath, format{"png"}, layer{"terrain"}, projection{"topdown"};
        std::vector<int> dimensions, area, includeBiomes, excludeBiomes;
        std::vector<std::string> includeBlocks, excludeBlocks;
        int threads{8}, cacheMB{32}, tileSize{1024}, pixels{256}, height{64};
        bool noPyramid{}, noLeaflet{}, noTransparent{}, benchmark{}, transparentVoid{}, outline{};
        bool all() const { return dimensions.size() == 1 && dimensions.front() == -1; }

        void bind(CLI::App& cmd) {
            cmd.add_option("--output", path, QCoreApplication::translate("CLI", "PNG file or output directory").toStdString())->required();
            cmd.add_option("--style", stylePath, QCoreApplication::translate("CLI", "Render style JSON file").toStdString());
            cmd.add_option("--format", format)->check(CLI::IsMember({"png", "tile"}))->capture_default_str();
            cmd.add_option("--dimension", dimensions,
                           QCoreApplication::translate("CLI", "Space-separated dimension IDs, or -1 for all").toStdString())
                ->expected(1, -1)
                ->default_str("0");
            cmd.add_option("--area", area, QCoreApplication::translate("CLI", "Inclusive block corners X1 Z1 X2 Z2").toStdString())
                ->expected(4);
            cmd.add_option("--layer", layer)->check(CLI::IsMember({"terrain", "biome", "cave"}))->capture_default_str();
            cmd.add_option("--projection", projection)->check(CLI::IsMember({"topdown", "oblique"}))->capture_default_str();
            cmd.add_option("--pixels-per-chunk", pixels)->check(CLI::IsMember({2, 4, 8, 16, 32, 64, 128, 256, 512}))->capture_default_str();
            cmd.add_option("--tile-size", tileSize)->check(CLI::IsMember({256, 512, 1024, 2048}))->capture_default_str();
            cmd.add_option("--threads", threads)->check(CLI::PositiveNumber)->capture_default_str();
            cmd.add_option("--tile-cache-mb", cacheMB)->check(CLI::PositiveNumber)->capture_default_str();
            cmd.add_flag("--no-pyramid", noPyramid, QCoreApplication::translate("CLI", "Write only the highest zoom level").toStdString());
            cmd.add_flag("--no-leaflet", noLeaflet, QCoreApplication::translate("CLI", "Omit the offline viewer").toStdString());
            cmd.add_flag("--no-transparent", noTransparent, QCoreApplication::translate("CLI", "Use an opaque background").toStdString());
            cmd.add_flag("--transparent-void", transparentVoid);
            cmd.add_flag("--outline", outline);
            cmd.add_flag("--benchmark", benchmark,
                         QCoreApplication::translate("CLI", "Print live throughput and the final average").toStdString());
            cmd.add_option("--height", height)->check(CLI::Range(-64, 319));
            auto* blocks = cmd.add_option("--include-block", includeBlocks)->expected(1, -1);
            cmd.add_option("--exclude-block", excludeBlocks)->expected(1, -1)->excludes(blocks);
            auto* biomes = cmd.add_option("--include-biome", includeBiomes)->expected(1, -1);
            cmd.add_option("--exclude-biome", excludeBiomes)->expected(1, -1)->excludes(biomes);
        }

        QString apply(const CLI::App& cmd, MapExportJob& job) const {
            auto& out = job.output;
            if (QString::fromStdString(path).trimmed().isEmpty()) return QCoreApplication::translate("CLI", "Empty output path.");
            out.destination = QUrl::fromLocalFile(QFileInfo(QString::fromStdString(path)).absoluteFilePath());
            if (format == "tile")
                out.format = MapOutputConfig::Format::XYZ;
            else if (cmd.count("--tile-size") || noPyramid || noLeaflet)
                return QCoreApplication::translate("CLI", "Tile options require --format tile.");
            out.tileSize = tileSize;
            out.pyramid = !noPyramid;
            out.leaflet = !noLeaflet;
            out.transparent = !noTransparent;
            out.pixelsPerChunk = pixels;
            job.execution = {threads, cacheMB};
            if (cmd.count("--style")) {
                auto file = QUrl::fromLocalFile(QString::fromStdString(stylePath));
                if (auto error = io::MapExportConfig::loadStyle(file, job.style); !error.isEmpty()) return error;
            }
            MapExportEntry entry;
            if (!area.empty()) {
                const int x = std::min(area[0], area[2]), z = std::min(area[1], area[3]);
                const qint64 w = qint64(std::max(area[0], area[2])) - x + 1, h = qint64(std::max(area[1], area[3])) - z + 1;
                if (w > INT_MAX || h > INT_MAX || !MapExportArea::validRectangle(x, z, int(w), int(h)))
                    return QCoreApplication::translate("CLI", "Area exceeds the supported coordinate range.");
                entry.area = MapExportArea::rectangle({x, z, int(w), int(h)});
            }
            auto& c = entry.content;
            c.layer = layer == "terrain" ? MapLayer::Terrain : layer == "biome" ? MapLayer::Biome : MapLayer::Cave;
            c.projection = projection == "topdown" ? TerrainProjection::TopDown : TerrainProjection::Oblique;
            c.outline = outline;
            c.transparentVoid = transparentVoid;
            auto& f = c.filter;
            f.enable_layer_ = cmd.count("--height") != 0;
            f.layer = height;
            if (!includeBlocks.empty()) {
                f.block_black_mode_ = false;
                f.blocks_list_.clear();
                f.blocks_list_.insert(includeBlocks.begin(), includeBlocks.end());
            } else
                f.blocks_list_.insert(excludeBlocks.begin(), excludeBlocks.end());
            f.biome_black_mode_ = includeBiomes.empty();
            const auto& biomes = f.biome_black_mode_ ? excludeBiomes : includeBiomes;
            f.biomes_list_.insert(biomes.begin(), biomes.end());
            job.forceBatch = all();
            if (all()) entry.id = QStringLiteral("0");
            if (dimensions.empty() || all())
                job.maps.push_back(entry);
            else {
                QSet<int> seen;
                for (int dim : dimensions) {
                    if (dim == -1 || !ChunkCoordsIndex::validDimension(dim))
                        return QCoreApplication::translate("CLI", "Invalid dimension. Use -1 alone for all dimensions.");
                    if (seen.contains(dim)) continue;
                    seen.insert(dim);
                    c.dimension = dim;
                    entry.id = QString::number(dim);
                    job.maps.push_back(entry);
                }
            }
            return job.validate();
        }
    };

    struct Benchmark {
        MapExportTimings timings;
        std::atomic<qulonglong> keys{0};
        std::atomic_bool exporting{false};
        qint64 previousNs{}, previousUnits{};
        qulonglong previousKeys{};

        void printTimings(bool tiled) const {
            const auto& t = timings;
            const auto ms = [](qint64 ns) { return QString::number(ns / 1e6, 'f', 2); };
            QTextStream out(stderr);
            out << QCoreApplication::translate("CLI", "[benchmark] Wall time (ms): world open=%1, index wait=%2, renderer init=%3")
                       .arg(ms(t.open), ms(t.index), ms(t.rendererInit))
                << '\n';
            out << QCoreApplication::translate(
                       "CLI",
                       "[benchmark] Bake workers (ms, summed): LevelDB read=%1, decode=%2, other load=%3, terrain bake=%4, chunks=%5")
                       .arg(ms(t.rawRead), ms(t.decode), ms(t.load - t.rawRead - t.decode), ms(t.bake), QString::number(t.chunks.load()))
                << '\n';
            out << QCoreApplication::translate("CLI",
                                               "[benchmark] Render thread (ms): bake wait=%1, draw commands=%2, submit + readback=%3")
                       .arg(ms(t.bakeWait), ms(t.drawCommands), ms(t.submitReadback))
                << '\n';
            if (tiled)
                out << QCoreApplication::translate("CLI", "[benchmark] Tiles (ms): combine=%1, queue wait=%2")
                           .arg(ms(t.combine), ms(t.tileQueueWait))
                    << '\n';
            else
                out << QCoreApplication::translate("CLI", "[benchmark] Encoder (ms): waiting for strips=%1").arg(ms(t.encoderWait)) << '\n';
            out << QCoreApplication::translate("CLI", "[benchmark] PNG (ms, summed): encode=%1, file I/O=%2").arg(ms(t.encode), ms(t.write))
                << Qt::endl;
        }

        void print(const MapExportProgress& progress, bool tiled, bool final) {
            const auto now = progress.elapsed.nsecsElapsed();
            const double seconds = std::max<qint64>(1, now - (final ? 0 : previousNs)) / 1e9;
            const auto scanned = keys.load();
            const auto units = tiled ? progress.writtenTiles.load() : progress.renderedPixels.load();
            const auto rate = (units - (final ? 0 : previousUnits)) / seconds;
            QTextStream out(stderr);
            out << (final ? QCoreApplication::translate("CLI", "[benchmark] Average over %1 s").arg(seconds, 0, 'f', 3)
                          : QCoreApplication::translate("CLI", "[benchmark] %1% · Last %2 s")
                                .arg(progress.percent.load(), 0, 'f', 2)
                                .arg(seconds, 0, 'f', 2));
            if (!exporting.load() && !final) {
                out << QCoreApplication::translate("CLI", " · %1 keys/s").arg((scanned - previousKeys) / seconds, 0, 'f', 0);
            } else if (tiled) {
                out << QCoreApplication::translate("CLI", " · %1 tiles/s · %2 tiles written").arg(rate, 0, 'f', 2).arg(units);
            } else {
                out << QCoreApplication::translate("CLI", " · %1 MPix/s · %2 pixels rendered").arg(rate / 1e6, 0, 'f', 3).arg(units);
            }
            out << Qt::endl;
            if (final) printTimings(tiled);
            previousKeys = scanned;
            previousNs = now;
            previousUnits = units;
        }
    };

    QString runExport(const QString& world, MapExportJob job, const MapExporter& exporter, MapExportProgress& progress,
                      Benchmark* benchmark) {
        setting::Settings settings;
        settings.threadCount = job.execution.threadCount;
        settings.gpuTileSnapshotCacheSizeMB = job.execution.tileCacheSizeMB;
        settings.renderStyle = job.style;
        AsyncLevelLoader loader(settings);
        const bool index = job.forceBatch || job.output.tiled() ||
                           std::ranges::any_of(job.maps, [](const auto& map) { return map.area.type == MapExportArea::Type::Dimension; });
        loader.setPreloadAllChunkCoords(index);
        loader.setChunkOverviewEnabled(false);
        QEventLoop wait;
        QString failure;
        QObject::connect(&loader, &AsyncLevelLoader::chunkCoordsPreloadFinished, &wait, &QEventLoop::quit);
        QObject::connect(&loader, &AsyncLevelLoader::chunkCoordsPreloadFailed, &wait, [&](const QString& error) {
            failure = error.isEmpty() ? QCoreApplication::translate("CLI", "Failed to index chunks.") : error;
            wait.quit();
        });
        QObject::connect(&loader, &AsyncLevelLoader::chunkCoordsPreloadProgress, &wait, [benchmark](qulonglong keys, qulonglong chunks) {
            if (benchmark) benchmark->keys = keys;
            QTextStream(stderr) << QCoreApplication::translate("CLI", "Indexing: %1 keys, %2 chunks").arg(keys).arg(chunks) << Qt::endl;
        });
        QElapsedTimer phase;
        if (benchmark) phase.start();
        auto result = world_database::open(world, world_database::XorSettings::fromSettings(settings),
                                           [&](const std::string& key, std::shared_ptr<leveldb::Env> env) {
                                               return loader.open(world.toStdString(), key, std::move(env));
                                           });
        if (result != world_database::OpenError::None) return world_database::errorMessage(result, world);
        if (benchmark) benchmark->timings.open = phase.nsecsElapsed();
        if (index && !loader.chunkCoordsReady()) {
            if (benchmark) phase.start();
            wait.exec();
            if (benchmark) benchmark->timings.index = phase.nsecsElapsed();
        }
        if (!failure.isEmpty()) return failure;
        if (job.forceBatch) {
            const auto prototype = job.maps.front();
            job.maps.clear();
            for (const auto& [dim, count] : loader.chunkCoords().dimensionCounts()) {
                if (!count) continue;
                auto& entry = job.maps.emplace_back(prototype);
                entry.content.dimension = dim;
                entry.id = QString::number(dim);
            }
            if (job.maps.empty()) return QCoreApplication::translate("CLI", "No dimensions with indexed chunks.");
        }

        if (job.output.tiled() || job.forceBatch || job.maps.size() > 1) {
            if (auto error = io::fileSystem().makeDirectory(job.output.destination); !error.isEmpty()) return error;
        }
        if (benchmark) benchmark->exporting = true;
        return exporter(loader, job, progress);
    }

    int fail(const QString& message) {
        QTextStream(stderr) << message << Qt::endl;
        return 1;
    }
}  // namespace

int main(int argc, char** argv) {
    CLI::App app;
    app.set_version_flag("--version", "BedrockMapCLI " BEDROCKMAP_VERSION);
    auto command = app.add_subcommand("export-map", QCoreApplication::translate("CLI", "Export maps from a Bedrock world").toStdString());
    std::string worldPath;
    ExportOptions options;
    command
        ->add_option("--world-path", worldPath,
                     QCoreApplication::translate("CLI", "World directory containing level.dat and db").toStdString())
        ->required();
    options.bind(*command);
    CLI11_PARSE(app, argc, app.ensure_utf8(argv));
    if (!*command) {
        QTextStream(stdout) << QString::fromStdString(app.help());
        return 0;
    }

    QGuiApplication qt(argc, argv);
    MapExportJob job;
    if (auto error = options.apply(*command, job); !error.isEmpty()) return fail(error);
    const QDir dir(QString::fromStdString(worldPath));
    if (worldPath.empty() || !io::fileSystem().stat(QUrl::fromLocalFile(dir.absoluteFilePath("level.dat"))).info.isFile ||
        !io::fileSystem().stat(QUrl::fromLocalFile(dir.absoluteFilePath("db"))).info.isDirectory)
        return fail(QCoreApplication::translate("CLI", "Invalid world directory: %1").arg(dir.absolutePath()));
    const QFileInfo target(job.output.destination.toLocalFile());
    if (!job.output.tiled() && !job.forceBatch && job.maps.size() == 1) {
        const auto relative = QDir(dir.canonicalPath()).relativeFilePath(io::canonicalLocalPath(target.absoluteFilePath())).toLower();
        if ((!options.stylePath.empty() && target == QFileInfo(QString::fromStdString(options.stylePath))) || relative == "level.dat" ||
            relative.startsWith("db/") || relative == "levelname.txt" || relative == "level.dat_old")
            return fail(QCoreApplication::translate("CLI", "Unsafe output file: %1").arg(target.absoluteFilePath()));
    }
    constant::initColorTable();
    MapExporter exporter;
    if (!exporter.isValid()) return fail(QCoreApplication::translate("CLI", "Cannot initialize the offscreen renderer."));
    MapExportProgress progress;
    Benchmark benchmark;
    if (options.benchmark) progress.timings = &benchmark.timings;
    progress.mapCount = int(job.maps.size());
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &qt, [&] {
        if (options.benchmark) {
            benchmark.print(progress, job.output.tiled(), false);
            return;
        }
        QTextStream out(stderr);
        out << QCoreApplication::translate("CLI", "Map %1/%2 · %3%")
                   .arg(progress.mapIndex.load() + 1)
                   .arg(progress.mapCount.load())
                   .arg(progress.percent.load(), 0, 'f', 2);
        if (job.output.tiled()) out << QCoreApplication::translate("CLI", " · %1 tiles written").arg(progress.writtenTiles.load());
        out << Qt::endl;
    });
    timer.start(2000);
    QFutureWatcher<QString> worker;
    QObject::connect(&worker, &QFutureWatcher<QString>::finished, &qt, &QCoreApplication::quit);
    worker.setFuture(QtConcurrent::run(
        [&] { return runExport(dir.absolutePath(), job, exporter, progress, options.benchmark ? &benchmark : nullptr); }));
    qt.exec();
    const auto error = worker.result();
    if (!error.isEmpty()) return fail(error);
    if (options.benchmark) benchmark.print(progress, job.output.tiled(), true);
    // Keep the path on its own so scripts can capture stdout directly.
    QTextStream(stderr) << QCoreApplication::translate("CLI", "Export complete. Output path:") << Qt::endl;
    QTextStream(stdout) << QFileInfo(progress.destination.toLocalFile()).absoluteFilePath() << Qt::endl;
    return 0;
}
