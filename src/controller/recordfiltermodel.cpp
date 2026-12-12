#include "controller/recordfiltermodel.h"

#include <QRegularExpression>
#include <QVariantMap>
#include <utility>

namespace {
    constexpr int kFilterDelayMs = 180;

    class RecordFilter {
       public:
        RecordFilter(const QString& text, bool regex) : regex_(regex) {
            const QString trimmed = text.trimmed();
            needle_ = trimmed.toCaseFolded();
            if (regex_ && !trimmed.isEmpty()) {
                expression_.setPattern(trimmed);
                expression_.setPatternOptions(QRegularExpression::CaseInsensitiveOption);
                valid_ = expression_.isValid();
            }
        }

        [[nodiscard]] bool valid() const { return valid_; }

        /// `folded_label` must equal `label.toCaseFolded()`.
        [[nodiscard]] bool matches(const QString& label, const QString& folded_label) const {
            if (!valid_) return false;
            if (needle_.isEmpty()) return true;
            return regex_ ? expression_.match(label).hasMatch() : folded_label.contains(needle_);
        }

       private:
        QString needle_;
        QRegularExpression expression_;
        bool regex_{false};
        bool valid_{true};
    };
}  // namespace

RecordFilterModel::RecordFilterModel(QObject* parent) : QAbstractListModel(parent) {
    filter_timer_.setSingleShot(true);
    filter_timer_.setInterval(kFilterDelayMs);
    connect(&filter_timer_, &QTimer::timeout, this, &RecordFilterModel::rebuildFilter);
}

void RecordFilterModel::setFilterText(const QString& text) {
    if (filter_text_ == text) return;
    filter_text_ = text;
    emit filterChanged();
    filter_timer_.start();
}

void RecordFilterModel::setFilterRegex(bool enable) {
    if (filter_regex_ == enable) return;
    filter_regex_ = enable;
    emit filterChanged();
    filter_timer_.start();
}

QString RecordFilterModel::currentIcon() const {
    const int filtered_index = currentIndex();
    return filtered_index >= 0 ? iconAt(filtered_index) : QString{};
}

int RecordFilterModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QVariant RecordFilterModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= filtered_indices_.size()) return {};
    const int source_index = filtered_indices_.at(index.row());
    const SourceEntry& entry = source_entries_.at(source_index);
    switch (role) {
        case Qt::DisplayRole:
        case LabelRole:
            return entry.label;
        case IconRole:
            return entry.icon;
        case SourceIndexRole:
            return source_index;
        default:
            return {};
    }
}

QHash<int, QByteArray> RecordFilterModel::roleNames() const {
    return {{LabelRole, "label"}, {IconRole, "itemIcon"}, {SourceIndexRole, "sourceIndex"}};
}

int RecordFilterModel::sourceIndexAt(int filteredIndex) const {
    if (filteredIndex < 0 || filteredIndex >= filtered_indices_.size()) return -1;
    return filtered_indices_.at(filteredIndex);
}

QString RecordFilterModel::iconAt(int filteredIndex) const {
    const int source_index = sourceIndexAt(filteredIndex);
    return source_index >= 0 ? source_entries_.at(source_index).icon : QString{};
}

QVariantList RecordFilterModel::dialogItems() const {
    QVariantList result;
    result.reserve(filtered_indices_.size());
    for (const int source_index : filtered_indices_) {
        result.append(
            QVariantMap{{QStringLiteral("text"), source_entries_.at(source_index).label}, {QStringLiteral("value"), source_index}});
    }
    return result;
}

void RecordFilterModel::flushFilter() {
    if (!filter_timer_.isActive()) return;
    filter_timer_.stop();
    rebuildFilter();
}

void RecordFilterModel::setSourceEntries(QVector<SourceEntry> entries) {
    filter_timer_.stop();
    source_entries_ = std::move(entries);
    rebuildFilter();
}

void RecordFilterModel::setCurrentSourceIndex(int index) {
    if (current_source_index_ == index) return;
    current_source_index_ = index;
    updateCurrentIndex();
}

RecordFilterModel::SourceEntry RecordFilterModel::makeEntry(QString label, QString icon) {
    QString search_text = label.toCaseFolded();
    return {std::move(label), std::move(icon), std::move(search_text)};
}

void RecordFilterModel::rebuildFilter() {
    QVector<int> next_filtered;
    const RecordFilter filter(filter_text_, filter_regex_);
    if (filter.valid()) {
        next_filtered.reserve(source_entries_.size());
        for (int index = 0; index < source_entries_.size(); ++index) {
            const SourceEntry& entry = source_entries_.at(index);
            if (filter.matches(entry.label, entry.search_text)) next_filtered.append(index);
        }
    }

    beginResetModel();
    filtered_indices_ = std::move(next_filtered);
    endResetModel();
    emit countChanged();
    updateCurrentIndex();
}

void RecordFilterModel::updateCurrentIndex() {
    const int next_index = currentIndex();
    if (current_filtered_index_ == next_index) {
        emit currentIconChanged();
        return;
    }
    current_filtered_index_ = next_index;
    emit currentIndexChanged();
    emit currentIconChanged();
}

RecordListFilterModel::RecordListFilterModel(QObject* parent) : RecordFilterModel(parent) {}

void RecordListFilterModel::setSourceModel(QAbstractItemModel* model) {
    if (source_ == model) return;
    if (source_) disconnect(source_, nullptr, this, nullptr);
    source_ = model;
    if (source_) {
        const auto refresh = [this] { rebuildSourceEntries(); };
        connect(source_, &QAbstractItemModel::modelReset, this, refresh);
        connect(source_, &QAbstractItemModel::rowsInserted, this, refresh);
        connect(source_, &QAbstractItemModel::rowsRemoved, this, refresh);
        connect(source_, &QAbstractItemModel::rowsMoved, this, refresh);
        connect(source_, &QAbstractItemModel::layoutChanged, this, refresh);
        connect(source_, &QAbstractItemModel::dataChanged, this, refresh);
        // The source is partially destroyed here; do not query it.
        connect(source_, &QObject::destroyed, this, [this] { setSourceEntries({}); });
    }
    emit sourceModelChanged();
    rebuildSourceEntries();
}

void RecordListFilterModel::setCurrentSourceIndex(int index) {
    if (currentSourceIndex() == index) return;
    RecordFilterModel::setCurrentSourceIndex(index);
    emit currentSourceIndexChanged();
}

void RecordListFilterModel::rebuildSourceEntries() {
    QVector<SourceEntry> entries;
    if (source_) {
        const QHash<int, QByteArray> roles = source_->roleNames();
        const int label_role = roles.key(QByteArrayLiteral("label"), Qt::DisplayRole);
        const int icon_role = roles.key(QByteArrayLiteral("itemIcon"), -1);
        const int rows = source_->rowCount();
        entries.reserve(rows);
        for (int row = 0; row < rows; ++row) {
            const QModelIndex index = source_->index(row, 0);
            entries.push_back(makeEntry(index.data(label_role).toString(), icon_role >= 0 ? index.data(icon_role).toString() : QString{}));
        }
    }
    setSourceEntries(std::move(entries));
}
