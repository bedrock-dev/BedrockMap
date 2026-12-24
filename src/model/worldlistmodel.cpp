#include "model/worldlistmodel.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QUrl>
#include <QVariantMap>
#include <utility>

#include "loader/worldsource.h"

namespace {

    QString formatSize(std::int64_t bytes) {
        if (bytes < 1024) return QStringLiteral("%1 B").arg(bytes);
        if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(bytes / 1024);
        if (bytes < 1024LL * 1024 * 1024) return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
        return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
    }

    QString formatTime(std::int64_t timestamp) {
        if (timestamp <= 0) return {};
        return QDateTime::fromSecsSinceEpoch(timestamp).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    }

}  // namespace

WorldMetadataListModel::WorldMetadataListModel(QObject* parent) : QAbstractListModel(parent) {}

int WorldMetadataListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(worlds_.size());
}

QVariant WorldMetadataListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    return valueForRole(worlds_[static_cast<std::size_t>(index.row())], role);
}

QHash<int, QByteArray> WorldMetadataListModel::roleNames() const {
    return {
        {PathRole, "path"},
        {NameRole, "name"},
        {VersionRole, "version"},
        {TimeRole, "time"},
        {SizeRole, "size"},
        {SizeBytesRole, "sizeBytes"},
        {ModifiedRole, "modified"},
        {SourceRole, "source"},
        {ThumbnailRole, "thumbnail"},
        {XorEncryptedRole, "xorEncrypted"},
        {AppInternalRole, "appInternal"},
    };
}

void WorldMetadataListModel::setWorlds(std::vector<WorldMetadata> worlds) {
    if (worlds_ == worlds) return;
    beginResetModel();
    worlds_ = std::move(worlds);
    endResetModel();
}

QVariant WorldMetadataListModel::valueForRole(const WorldMetadata& metadata, int role) {
    switch (role) {
        case Qt::DisplayRole:
        case NameRole:
            return QString::fromStdString(metadata.levelName.empty() ? metadata.path : metadata.levelName);
        case PathRole:
            return QString::fromStdString(metadata.path);
        case VersionRole:
            return QString::fromStdString(metadata.version);
        case TimeRole:
            return formatTime(metadata.lastModified);
        case SizeRole:
            return formatSize(metadata.sizeBytes);
        case SizeBytesRole:
            return static_cast<qlonglong>(metadata.sizeBytes);
        case ModifiedRole:
            return static_cast<qlonglong>(metadata.lastModified);
        case SourceRole:
            return worldSourceLabel(metadata.sourceKind);
        case ThumbnailRole: {
            if (!metadata.thumbnailDataUrl.empty()) return QUrl(QString::fromStdString(metadata.thumbnailDataUrl));
            return QUrl();
        }
        case XorEncryptedRole:
            return metadata.xorEncrypted;
        case AppInternalRole:
            return metadata.sourceKind == WorldSourceKind::AppInternal;
        default:
            return {};
    }
}

WorldListModel::WorldListModel(QObject* parent)
    : WorldMetadataListModel(parent), scan_service_(this), recent_model_(this), recent_model_proxy_(this), filtered_model_(this) {
    recent_model_proxy_.setSourceModel(&recent_model_);
    recent_model_proxy_.setSortCaseSensitivity(Qt::CaseInsensitive);
    filtered_model_.setSourceModel(this);
    filtered_model_.setFilterRole(SourceRole);
    filtered_model_.setSortCaseSensitivity(Qt::CaseInsensitive);
    applyWorldSort();
    connect(&scan_service_, &WorldScanService::finished, this, &WorldListModel::updateWorldLists);
    connect(&scan_service_, &WorldScanService::missingRecentPathsFound, this,
            [this](const QStringList& paths) { recent_store_.removeConfirmedMissing(paths); });
    connect(&scan_service_, &WorldScanService::recentWorldsChanged, this, &WorldListModel::updateRecentWorlds);
    connect(&scan_service_, &WorldScanService::partialWorldsChanged, this, &WorldListModel::updatePartialWorlds);
    connect(&scan_service_, &WorldScanService::loadingChanged, this, &WorldListModel::loadingChanged);
    connect(&scan_service_, &WorldScanService::errorChanged, this, &WorldListModel::errorChanged);
}

void WorldListModel::setSourceFilter(const QString& source) {
    if (source_filter_ == source) return;
    source_filter_ = source;
    // Match the complete stable label rather than a substring. An empty
    // filter represents all sources.
    filtered_model_.setFilterRegularExpression(source.isEmpty() ? QString{}
                                                                : QRegularExpression::anchoredPattern(QRegularExpression::escape(source)));
    emit sourceFilterChanged();
}

void WorldListModel::setWorldSort(const QString& sort) {
    const QString normalized = sort == QStringLiteral("size") || sort == QStringLiteral("name") || sort == QStringLiteral("modified")
                                   ? sort
                                   : QStringLiteral("modified");
    if (world_sort_ == normalized) return;
    world_sort_ = normalized;
    applyWorldSort();
    emit worldSortChanged();
}

void WorldListModel::applyWorldSort() {
    int role = ModifiedRole;
    Qt::SortOrder order = Qt::DescendingOrder;
    if (world_sort_ == QStringLiteral("size")) {
        role = SizeBytesRole;
    } else if (world_sort_ == QStringLiteral("name")) {
        role = NameRole;
        order = Qt::AscendingOrder;
    }
    recent_model_proxy_.setSortRole(role);
    recent_model_proxy_.sort(0, order);
    filtered_model_.setSortRole(role);
    filtered_model_.sort(0, order);
}

void WorldListModel::refresh() { scan_service_.start(recent_store_.paths(), true, worlds().empty()); }

void WorldListModel::recordRecentWorld(const QString& path) {
    recent_store_.add(path);
    recent_store_.save();
    scan_service_.start(recent_store_.paths(), false);
}

void WorldListModel::updateWorldLists(bool scannedSources) {
    updateRecentWorlds();
    if (scannedSources) setWorlds(scan_service_.worlds());
    updateSourceLists(scannedSources, scannedSources);
}

void WorldListModel::updateRecentWorlds() {
    const int previous_count = recent_model_.rowCount();
    recent_model_.setWorlds(scan_service_.recentWorlds());
    if (previous_count != recent_model_.rowCount()) emit recentWorldCountChanged();
}

void WorldListModel::updatePartialWorlds() {
    setWorlds(scan_service_.worlds());
    updateSourceLists(false, false);
}

void WorldListModel::updateSourceLists(bool updateScanSources, bool allowFilterReset) {
    if (updateScanSources) {
        QVariantList scan_sources;
        for (const auto& source : scan_service_.sources()) {
            scan_sources.append(QVariantMap{{QStringLiteral("path"), source.path},
                                            {QStringLiteral("label"), worldSourceLabel(source.kind)},
                                            {QStringLiteral("removable"), source.kind == WorldSourceKind::Other},
                                            {QStringLiteral("customPaths"), source.customPaths},
                                            {QStringLiteral("scanError"), source.scanError}});
        }
        if (sources_ != scan_sources) {
            sources_ = std::move(scan_sources);
            emit sourcesChanged();
        }
    }

    QStringList source_options;
    for (const auto& world : worlds()) {
        const QString source = worldSourceLabel(world.sourceKind);
        if (!source_options.contains(source)) source_options.append(source);
    }
    const bool sourcesChanged = source_options_ != source_options;
    source_options_ = std::move(source_options);
    if (allowFilterReset && !source_filter_.isEmpty() && !source_options_.contains(source_filter_)) setSourceFilter({});
    if (sourcesChanged) emit sourceOptionsChanged();
}
