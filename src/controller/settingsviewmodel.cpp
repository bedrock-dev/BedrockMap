#include "controller/settingsviewmodel.h"

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFont>
#include <QFontInfo>
#include <QGuiApplication>
#include <QSettings>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>

#include "base/apppaths.h"
#include "base/config.h"
#include "base/platform.h"
#include "io/documentio.h"
#include "loader/worldsource.h"

namespace {
    constexpr qint64 kMaximumBackgroundImageBytes = 64LL * 1024 * 1024;

    QUrl backgroundImageLocation() { return QUrl::fromLocalFile(app_paths::configDirectory() + QStringLiteral("/background.img")); }

    struct CustomWorldPathValidation {
        QString path;
        QString error;
    };

    CustomWorldPathValidation validateCustomWorldPath(const QString& path, bool scanLeviPath) {
        const QString local = io::resolveLocalPath(path.trimmed());
        if (local.isEmpty() || local.contains(u'\n') || local.contains(u'\r') || !QDir::isAbsolutePath(local))
            return {{}, SettingsViewModel::tr("Enter an absolute folder path.")};

        const QString normalized = io::canonicalLocalPath(local);
        const auto built_in = makeWorldSources({}, scanLeviPath);
        if (std::ranges::any_of(built_in, [&normalized](const WorldSource& source) { return source.path == normalized; }))
            return {{}, SettingsViewModel::tr("This folder is already a built-in scan source.")};

        const auto status = io::fileSystem().stat(QUrl::fromLocalFile(normalized));
        if (status.ok() && status.info.exists && !status.info.isDirectory && !status.info.isLink)
            return {{}, SettingsViewModel::tr("This path points to a file. Choose a folder.")};
        return {normalized, {}};
    }
}  // namespace

SettingsViewModel::SettingsViewModel(QObject* parent) : QObject(parent), values_(setting::saved()) {
    QSettings settings(app_paths::configFile(), QSettings::IniFormat);
    startup_notice_required_ = !settings.value(QStringLiteral("Startup/notice_acknowledged"), false).toBool();
}

void SettingsViewModel::emitAllChanged() {
    emit colorThemeChanged();
    emit languageChanged();
    emit fontSizeChanged();
    emit accentColorChanged();
    emit settingsChanged();
}

int SettingsViewModel::defaultFontSize() const { return constant::DEFAULT_FONT_POINT_SIZE; }

bool SettingsViewModel::save() {
    const bool sourcesChanged = values_.scanLeviPath != setting::saved().scanLeviPath;
    const QString error = setting::save(values_);
    if (!error.isEmpty()) {
        emit errorChanged(error);
        return false;
    }
    if (sourcesChanged) emit worldSourcesChanged();
    emit settingsSaved();
    return true;
}
void SettingsViewModel::acknowledgeStartupNotice() {
    if (!startup_notice_required_) return;
    QSettings settings(app_paths::configFile(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("Startup/notice_acknowledged"), true);
    settings.sync();
    startup_notice_required_ = false;
    emit startupNoticeRequiredChanged();
}

void SettingsViewModel::reset() {
    setting::Settings defaults;
    defaults.customWorldPaths = std::move(values_.customWorldPaths);
    values_ = std::move(defaults);
    emitAllChanged();
}

QString SettingsViewModel::importBackgroundImage(const QUrl& source) {
    const io::ReadResult result = io::fileSystem().readAll(source, kMaximumBackgroundImageBytes);
    if (!result.ok()) return tr("Could not import the background image: %1").arg(result.error);

    const QUrl destination = backgroundImageLocation();
    const QString error = io::DocumentIo::writeBytes(destination, result.data);
    if (!error.isEmpty()) return tr("Could not import the background image: %1").arg(error);

    values_.backgroundImage = destination.toString() + QStringLiteral("?v=") + QString::number(QDateTime::currentMSecsSinceEpoch());
    emit settingsChanged();
    return {};
}

QString SettingsViewModel::clearBackgroundImage() {
    if (!values_.backgroundImage.isEmpty()) {
        values_.backgroundImage.clear();
        emit settingsChanged();
    }
    const QUrl location = backgroundImageLocation();
    const io::StatResult stat = io::fileSystem().stat(location);
    return stat.info.exists ? io::fileSystem().remove(location) : QString{};
}

QString SettingsViewModel::externalStorageDirectory() const { return platform::externalStorageDirectory(); }
void SettingsViewModel::setColorTheme(const QString& v) {
    if (v != QStringLiteral("light") && v != QStringLiteral("dark") && v != QStringLiteral("black") && v != QStringLiteral("system"))
        return;
    if (values_.colorTheme == v) return;
    values_.colorTheme = v;
    emit colorThemeChanged();
}
void SettingsViewModel::setTileColorScheme(const QString& v) {
    if ((v != QStringLiteral("dark") && v != QStringLiteral("light")) || values_.renderStyle.tileColorScheme == v) return;
    values_.renderStyle.tileColorScheme = v;
    emit settingsChanged();
}
void SettingsViewModel::setInitialMapPosition(const QString& v) {
    if (v != QStringLiteral("origin") && v != QStringLiteral("world_spawn") && v != QStringLiteral("player")) return;
    if (values_.initialMapPosition == v) return;
    values_.initialMapPosition = v;
    emit settingsChanged();
}
void SettingsViewModel::setAccentColor(const QString& v) {
    // An empty value clears the override; anything else has to be a colour the
    // QML side can use, so invalid text is ignored instead of being persisted.
    const QString trimmed = v.trimmed();
    if (trimmed.isEmpty()) {
        if (values_.accentColor.isEmpty()) return;
        values_.accentColor.clear();
        emit accentColorChanged();
        return;
    }
    if (!QColor::isValidColorName(trimmed) || values_.accentColor == trimmed) return;
    values_.accentColor = trimmed;
    emit accentColorChanged();
}
void SettingsViewModel::setBackgroundImage(const QString& v) {
    const QString trimmed = v.trimmed();
    if (values_.backgroundImage == trimmed) return;
    values_.backgroundImage = trimmed;
    emit settingsChanged();
}
void SettingsViewModel::setLanguage(const QString& v) {
    if (values_.language == v) return;
    values_.language = v;
    emit languageChanged();
}
void SettingsViewModel::setRenderBackend(const QString& v) {
    const QString normalized = v.trimmed().toLower();
    if (normalized != QStringLiteral("automatic") && normalized != QStringLiteral("opengl") && normalized != QStringLiteral("vulkan") &&
        normalized != QStringLiteral("d3d11")) {
        return;
    }
    if (values_.renderBackend == normalized) return;
    values_.renderBackend = normalized;
    emit settingsChanged();
}
void SettingsViewModel::setThreadCount(int v) {
    v = std::max(1, v);
    if (values_.threadCount == v) return;
    values_.threadCount = v;
    emit settingsChanged();
}
void SettingsViewModel::setMinimumScaleLevel(int v) {
    v = std::min(setting::normalizeZoomScale(v), values_.maximumScaleLevel);
    if (values_.minimumScaleLevel == v) return;
    values_.minimumScaleLevel = v;
    emit settingsChanged();
}
void SettingsViewModel::setMaximumScaleLevel(int v) {
    v = std::max(setting::normalizeZoomScale(v), values_.minimumScaleLevel);
    if (values_.maximumScaleLevel == v) return;
    values_.maximumScaleLevel = v;
    emit settingsChanged();
}
void SettingsViewModel::setPreloadAllChunkCoords(bool v) {
    if (values_.preloadAllChunkCoords == v) return;
    values_.preloadAllChunkCoords = v;
    emit settingsChanged();
}
void SettingsViewModel::setLeveldbXorMode(int v) {
    v = std::clamp(v, 0, 2);
    if (values_.leveldbXorMode == v) return;
    values_.leveldbXorMode = v;
    emit settingsChanged();
}
void SettingsViewModel::setLeveldbXorKey(const QString& v) {
    if (values_.leveldbXorKey == v) return;
    values_.leveldbXorKey = v;
    emit settingsChanged();
}

#define BM_SET_STRING(method, field, signal)           \
    void SettingsViewModel::method(const QString& v) { \
        if (values_.field == v) return;                \
        values_.field = v;                             \
        emit signal();                                 \
    }
#define BM_SET_INT(method, field, signal, minValue, maxValue) \
    void SettingsViewModel::method(int v) {                   \
        v = std::clamp(v, minValue, maxValue);                \
        if (values_.field == v) return;                       \
        values_.field = v;                                    \
        emit signal();                                        \
    }
#define BM_SET_BOOL(method, field, signal)   \
    void SettingsViewModel::method(bool v) { \
        if (values_.field == v) return;      \
        values_.field = v;                   \
        emit signal();                       \
    }
#define BM_SET_DOUBLE(method, field, signal, minValue, maxValue) \
    void SettingsViewModel::method(double v) {                   \
        v = std::clamp(v, minValue, maxValue);                   \
        if (values_.field == static_cast<float>(v)) return;      \
        values_.field = static_cast<float>(v);                   \
        emit signal();                                           \
    }

BM_SET_BOOL(setCollapseSidebarOnStartup, collapseSidebarOnStartup, settingsChanged)
BM_SET_BOOL(setShowMapDebugButton, showMapDebugButton, settingsChanged)
BM_SET_BOOL(setShowMapStatusBar, showMapStatusBar, settingsChanged)
BM_SET_BOOL(setShowMapCrosshair, showMapCrosshair, settingsChanged)
BM_SET_INT(setFontSize, fontSize, fontSizeChanged, 6, 96)
BM_SET_DOUBLE(setBackgroundImageOpacity, backgroundImageOpacity, settingsChanged, 0.0, 1.0)
BM_SET_BOOL(setGpuOrthographicView, gpuOrthographicView, settingsChanged)
BM_SET_BOOL(setChunkOverviewEnabled, chunkOverviewEnabled, settingsChanged)
BM_SET_DOUBLE(setGpuShadowStrength, renderStyle.shadow.strength, settingsChanged, 0.0, 1.0)
BM_SET_DOUBLE(setGpuAoStrength, renderStyle.ao.strength, settingsChanged, 0.0, 1.0)
void SettingsViewModel::setGpuAoSteps(int value) {
    value = RenderStyle::normalizeAoSteps(value);
    if (values_.renderStyle.ao.steps == value) return;
    values_.renderStyle.ao.steps = value;
    emit settingsChanged();
}

BM_SET_DOUBLE(setGpuBevelStrength, renderStyle.bevel.strength, settingsChanged, 0.0, 1.0)
BM_SET_DOUBLE(setGpuBevelWidth, renderStyle.bevel.width, settingsChanged, 0.25, 2.0)
BM_SET_DOUBLE(setGpuSaturation, renderStyle.color.saturation, settingsChanged, 0.0, 2.0)
BM_SET_DOUBLE(setGpuContrast, renderStyle.color.contrast, settingsChanged, 0.5, 1.5)
BM_SET_DOUBLE(setGpuBrightness, renderStyle.color.brightness, settingsChanged, 0.0, 2.0)
BM_SET_DOUBLE(setGpuBiomeBlendBlocks, renderStyle.color.biomeBlendBlocks, settingsChanged, 0.0, 16.0)
BM_SET_BOOL(setGpuShadowGaps, renderStyle.shadow.gaps, settingsChanged)
BM_SET_INT(setGpuShadowStep, renderStyle.shadow.step, settingsChanged, 4, 32)
BM_SET_INT(setGpuTileSnapshotCacheSizeMB, gpuTileSnapshotCacheSizeMB, settingsChanged, 8, 512)
BM_SET_BOOL(setGpuHighDetailMap, gpuHighDetailMap, settingsChanged)
BM_SET_INT(setCpuShadowLevel, renderStyle.shadow.level, settingsChanged, 0, 255)
BM_SET_DOUBLE(setPanInertia, panInertia, settingsChanged, 0.0, 1.0)
void SettingsViewModel::setMapSelectionColor(const QString& value) {
    const QColor color(value.trimmed());
    if (!color.isValid()) return;
    const QString rgba = color.name(QColor::HexArgb);
    if (values_.mapSelectionColor == rgba) return;
    values_.mapSelectionColor = rgba;
    emit settingsChanged();
}

BM_SET_STRING(setGridLineColor, gridLineColor, settingsChanged)
BM_SET_STRING(setVoidMapColor, renderStyle.voidColor, settingsChanged)
BM_SET_INT(setActorRenderStyle, actorRenderStyle, settingsChanged, 0, 1)
BM_SET_INT(setActorBorderWidth, actorBorderWidth, settingsChanged, 0, 32)
BM_SET_STRING(setActorBorderColor, actorBorderColor, settingsChanged)
BM_SET_STRING(setChunkEditorHighlightColor, chunkEditorHighlightColor, settingsChanged)
BM_SET_INT(setChunkEditorHighlightWidth, chunkEditorHighlightWidth, settingsChanged, 0, 64)
BM_SET_STRING(setVoxelSelectionColor, voxelSelectionColor, settingsChanged)
BM_SET_INT(setRegionCacheSize, regionCacheSize, settingsChanged, 0, 10000000)
BM_SET_INT(setEmptyRegionCacheSize, emptyRegionCacheSize, settingsChanged, 0, 10000000)
BM_SET_BOOL(setLoadGlobalData, loadGlobalData, settingsChanged)
BM_SET_BOOL(setFilterEmptyMapItems, filterEmptyMapItems, settingsChanged)
BM_SET_INT(setMaxGlobalDataLoadCount, maxGlobalDataLoadCount, settingsChanged, 0, 10000000)
BM_SET_BOOL(setTransparentWater, renderStyle.transparentWater, settingsChanged)
BM_SET_BOOL(setGpuGrassHeightEnabled, renderStyle.grass.enabled, settingsChanged)
BM_SET_DOUBLE(setGpuGrassHeightBase, renderStyle.grass.base, settingsChanged, -128.0, 512.0)
BM_SET_DOUBLE(setGpuGrassHeightRange, renderStyle.grass.range, settingsChanged, 1.0, 512.0)
BM_SET_STRING(setGpuGrassHeightColor, renderStyle.grass.color, settingsChanged)
BM_SET_BOOL(setCheckUpdate, checkUpdate, settingsChanged)

void SettingsViewModel::setBorderWidth(double value) {
    value = std::round(std::clamp(value, 0.0, 1.0) * 10.0) / 10.0;
    if (qFuzzyCompare(values_.borderWidth + 1.0, value + 1.0)) return;
    values_.borderWidth = value;
    emit settingsChanged();
}

void SettingsViewModel::setScanLeviPath(bool v) {
    if (values_.scanLeviPath == v) return;
    values_.scanLeviPath = v;
    emit settingsChanged();
}

QString SettingsViewModel::addCustomWorldPath(const QString& path) {
    const auto validation = validateCustomWorldPath(path, setting::saved().scanLeviPath);
    if (!validation.error.isEmpty()) return validation.error;
    return saveCustomWorldPath({}, validation.path, false);
}

void SettingsViewModel::setCustomWorldPath(const QString& existingPath, const QString& path) {
    if (custom_world_path_saving_) return;
    custom_world_path_saving_ = true;
    emit customWorldPathSavingChanged();
    QtConcurrent::run([path, scan_levi = setting::saved().scanLeviPath] { return validateCustomWorldPath(path, scan_levi); })
        .then(this,
              [this, existingPath](const CustomWorldPathValidation& validation) {
                  finishCustomWorldPathSave(validation.error.isEmpty() ? saveCustomWorldPath(existingPath, validation.path, true)
                                                                       : validation.error);
              })
        .onFailed(this, [this] { finishCustomWorldPathSave(tr("Could not validate the folder path.")); });
}

void SettingsViewModel::finishCustomWorldPathSave(const QString& error) {
    custom_world_path_saving_ = false;
    emit customWorldPathSavingChanged();
    emit customWorldPathSaved(error);
}

QString SettingsViewModel::saveCustomWorldPath(const QString& existingPath, const QString& normalized, bool reportDuplicate) {
    QStringList paths = values_.customWorldPaths;
    const qsizetype index = existingPath.isEmpty() ? -1 : paths.indexOf(existingPath);
    if (!existingPath.isEmpty() && index < 0) return tr("This folder is no longer in the list.");
    if (index >= 0 && paths.at(index) == normalized) return {};
    for (qsizetype i = 0; i < paths.size(); ++i) {
        if (i != index && io::canonicalLocalPath(paths.at(i)) == normalized)
            return reportDuplicate ? tr("This folder is already in the list.") : QString{};
    }
    if (index < 0)
        paths.append(normalized);
    else
        paths[index] = normalized;
    return applyCustomWorldPaths(std::move(paths));
}

QString SettingsViewModel::removeCustomWorldPath(const QString& path) {
    const QString normalized = io::canonicalLocalPath(path);
    QStringList paths = values_.customWorldPaths;
    if (paths.removeIf([&](const QString& existing) { return io::canonicalLocalPath(existing) == normalized; }) == 0) return {};
    return applyCustomWorldPaths(std::move(paths));
}

QString SettingsViewModel::applyCustomWorldPaths(QStringList paths) {
    if (QString error = setting::saveCustomWorldPaths(paths); !error.isEmpty()) return error;
    values_.customWorldPaths = std::move(paths);
    emit worldSourcesChanged();
    return {};
}

#undef BM_SET_STRING
#undef BM_SET_INT
#undef BM_SET_BOOL
#undef BM_SET_DOUBLE
