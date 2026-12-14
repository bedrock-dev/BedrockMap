#include "controller/globalstructuresection.h"

#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <string_view>
#include <utility>

#include "base/appcontext.h"
#include "controller/mcstructurevolumesource.h"
#include "io/documentio.h"

namespace {
    constexpr std::string_view STRUCTURE_KEY_PREFIX = "structuretemplate_mystructure:";

    /// Valid, unique rows in ascending order.
    QList<int> normalizedRows(const QList<int>& rows, int total) {
        QSet<int> unique_rows;
        for (const int row : rows) {
            if (row >= 0 && row < total) unique_rows.insert(row);
        }
        QList<int> result = unique_rows.values();
        std::sort(result.begin(), result.end());
        return result;
    }
}  // namespace

StructureRecordModel::StructureRecordModel(QObject* parent) : QAbstractListModel(parent) {}

int StructureRecordModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QVariant StructureRecordModel::data(const QModelIndex& index, int role) const {
    const auto* record = index.isValid() ? recordAt(index.row()) : nullptr;
    if (!record) return {};
    switch (role) {
        case Qt::DisplayRole:
        case LabelRole:
            return record->label;
        case IconRole:
            return QStringLiteral("structure");
        default:
            return {};
    }
}

QHash<int, QByteArray> StructureRecordModel::roleNames() const { return {{LabelRole, "label"}, {IconRole, "itemIcon"}}; }

void StructureRecordModel::setRecords(std::vector<StructureRecord> records) {
    beginResetModel();
    records_ = std::move(records);
    for (auto& record : records_) {
        record.dirty = false;
        record.persisted = true;
    }
    deleted_keys_.clear();
    endResetModel();
    emit countChanged();
    emit dirtyChanged();
}

const StructureRecord* StructureRecordModel::recordAt(int row) const {
    return row >= 0 && row < count() ? &records_[static_cast<std::size_t>(row)] : nullptr;
}

int StructureRecordModel::indexOfKey(const std::string& key) const {
    const auto it = std::find_if(records_.begin(), records_.end(), [&key](const auto& record) { return record.key == key; });
    return it == records_.end() ? -1 : static_cast<int>(it - records_.begin());
}

bool StructureRecordModel::containsKey(const std::string& key) const { return deleted_keys_.contains(key) || indexOfKey(key) >= 0; }

int StructureRecordModel::appendRecord(std::string key, QByteArray raw, QString label) {
    const int row = count();
    beginInsertRows({}, row, row);
    records_.push_back(StructureRecord{std::move(key), std::move(raw), std::move(label), true, false});
    endInsertRows();
    emit countChanged();
    emit dirtyChanged();
    return row;
}

bool StructureRecordModel::replaceRaw(int row, QByteArray raw) {
    if (row < 0 || row >= count()) return false;
    auto& record = records_[static_cast<std::size_t>(row)];
    record.raw = std::move(raw);
    record.dirty = true;
    emit dirtyChanged();
    return true;
}

bool StructureRecordModel::removeRecords(const QList<int>& rows) {
    const QList<int> selected_rows = normalizedRows(rows, count());
    if (selected_rows.isEmpty()) return false;
    beginResetModel();
    for (auto it = selected_rows.crbegin(); it != selected_rows.crend(); ++it) {
        const auto record = records_.begin() + *it;
        if (record->persisted) deleted_keys_.insert(record->key);
        records_.erase(record);
    }
    endResetModel();
    emit countChanged();
    emit dirtyChanged();
    return true;
}

bool StructureRecordModel::isDirty() const {
    return !deleted_keys_.empty() || std::any_of(records_.begin(), records_.end(), [](const auto& record) { return record.dirty; });
}

void StructureRecordModel::collectChanges(std::unordered_map<std::string, std::string>& changes) const {
    for (const auto& key : deleted_keys_) changes[key].clear();
    for (const auto& record : records_) {
        if (record.dirty) changes[record.key] = std::string(record.raw.constData(), static_cast<std::size_t>(record.raw.size()));
    }
}

void StructureRecordModel::markPersisted() {
    if (!isDirty()) return;
    for (auto& record : records_) {
        record.dirty = false;
        record.persisted = true;
    }
    deleted_keys_.clear();
    emit dirtyChanged();
}

GlobalStructureSection::GlobalStructureSection(std::vector<std::pair<std::string, QByteArray>> records, AppContext& context,
                                               QObject* parent)
    : GlobalDataSection(StructureKind,
                        GlobalDataSectionInfo{QStringLiteral("Structures"), QStringLiteral("S"), QStringLiteral("structure")}, parent),
      structure_preview_(std::make_unique<BlockVolumeController>(std::make_unique<McstructureVolumeSource>(), context)) {
    std::vector<StructureRecord> converted;
    converted.reserve(records.size());
    for (auto& [key, raw] : records) {
        QString label = labelForKey(key);
        converted.push_back(StructureRecord{std::move(key), std::move(raw), std::move(label)});
    }
    records_.setRecords(std::move(converted));
    connect(&records_, &StructureRecordModel::countChanged, this, &GlobalDataSection::countChanged);
    connect(&records_, &StructureRecordModel::dirtyChanged, this, &GlobalDataSection::dirtyChanged);
    if (records_.count() > 0) setCurrent(0);
}

void GlobalStructureSection::selectItem(int index) {
    if (index == current_index_ || !records_.recordAt(index)) return;
    setCurrent(index);
}

QString GlobalStructureSection::currentLabel() const {
    const auto* record = records_.recordAt(current_index_);
    return record ? record->label : QString{};
}

bool GlobalStructureSection::importStructure(const QUrl& url) {
    QByteArray raw;
    if (!readAndValidate(url, raw)) return false;
    auto key = uniqueKeyForFile(url);
    QString label = labelForKey(key);
    setCurrent(records_.appendRecord(std::move(key), std::move(raw), std::move(label)));
    setLastError({});
    return true;
}

bool GlobalStructureSection::replaceCurrentStructure(const QUrl& url) {
    if (!records_.recordAt(current_index_)) {
        setLastError(tr("Select a structure to replace."));
        return false;
    }
    QByteArray raw;
    if (!readAndValidate(url, raw)) return false;
    records_.replaceRaw(current_index_, std::move(raw));
    reloadPreview();
    setLastError({});
    return true;
}

bool GlobalStructureSection::exportCurrentStructure(const QUrl& url) {
    const auto* record = records_.recordAt(current_index_);
    if (!record || url.isEmpty()) {
        setLastError(tr("Select a structure to export."));
        return false;
    }
    if (const QString error = io::DocumentIo::writeBytes(url, record->raw); !error.isEmpty()) {
        setLastError(tr("Cannot write file: %1").arg(error));
        return false;
    }
    setLastError({});
    return true;
}

bool GlobalStructureSection::exportItems(const QList<int>& indices, const QUrl& url) {
    const QList<int> selected_indices = normalizedRows(indices, records_.count());
    if (selected_indices.isEmpty()) {
        setLastError(tr("There are no selected structure records to export."));
        return false;
    }
    // Several records are written back to back, like an .nbts record stack.
    QByteArray output;
    for (const int index : selected_indices) output.append(records_.recordAt(index)->raw);
    if (const QString error = io::DocumentIo::writeBytes(url, output); !error.isEmpty()) {
        setLastError(tr("Cannot write file: %1").arg(error));
        return false;
    }
    setLastError({});
    return true;
}

bool GlobalStructureSection::removeItems(const QList<int>& indices) {
    const QList<int> selected_indices = normalizedRows(indices, records_.count());
    if (selected_indices.isEmpty()) return false;
    const auto* current_record = records_.recordAt(current_index_);
    const std::string current_key = current_record ? current_record->key : std::string{};
    records_.removeRecords(selected_indices);

    // Keep the current record when it survives, otherwise select the record
    // that moved into the first removed position.
    int next_index = -1;
    if (records_.count() > 0) {
        next_index = current_key.empty() ? -1 : records_.indexOfKey(current_key);
        if (next_index < 0) next_index = std::min(selected_indices.front(), records_.count() - 1);
    }
    setCurrent(next_index);
    setLastError({});
    return true;
}

bool GlobalStructureSection::collectLevelDbChanges(std::unordered_map<std::string, std::string>& changes, QString& error) {
    records_.collectChanges(changes);
    error.clear();
    return true;
}

void GlobalStructureSection::markPersisted() { records_.markPersisted(); }

void GlobalStructureSection::setCurrent(int index) {
    current_index_ = index;
    emit currentIndexChanged();
    reloadPreview();
}

void GlobalStructureSection::reloadPreview() {
    const auto* record = records_.recordAt(current_index_);
    if (!record || record->raw.isEmpty())
        structure_preview_->clearPreview();
    else
        structure_preview_->load(BlockVolumeRequest(record->raw));
}

QString GlobalStructureSection::labelForKey(const std::string& key) {
    std::string_view view(key);
    if (view.starts_with(STRUCTURE_KEY_PREFIX)) view.remove_prefix(STRUCTURE_KEY_PREFIX.size());
    return QString::fromUtf8(view.data(), static_cast<qsizetype>(view.size()));
}

std::string GlobalStructureSection::uniqueKeyForFile(const QUrl& url) const {
    QString stem = QFileInfo(io::fileSystem().displayName(url)).completeBaseName().trimmed();
    if (stem.isEmpty()) stem = QStringLiteral("structure");
    const QString prefix = QString::fromLatin1(STRUCTURE_KEY_PREFIX.data(), static_cast<qsizetype>(STRUCTURE_KEY_PREFIX.size()));
    QString candidate = prefix + stem;
    int suffix = 2;
    while (records_.containsKey(candidate.toStdString())) candidate = prefix + stem + QStringLiteral("_") + QString::number(suffix++);
    return candidate.toStdString();
}

bool GlobalStructureSection::readAndValidate(const QUrl& url, QByteArray& raw) {
    auto read = io::fileSystem().readAll(url);
    if (!read.ok()) {
        setLastError(read.error);
        return false;
    }
    QString error;
    if (!McstructureVolumeSource::validate(read.data, error)) {
        setLastError(error);
        return false;
    }
    raw = std::move(read.data);
    return true;
}

void GlobalStructureSection::setLastError(const QString& error) {
    if (last_error_ == error) return;
    last_error_ = error;
    emit lastErrorChanged();
}
