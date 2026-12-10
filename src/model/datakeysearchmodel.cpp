#include "model/datakeysearchmodel.h"

#include <algorithm>
#include <utility>

#include "base/byteformat.h"

DataKeySearchModel::DataKeySearchModel(QObject* parent) : QAbstractListModel(parent) {}

int DataKeySearchModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(items_.size()); }

QVariant DataKeySearchModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) return {};
    if (role == Qt::DisplayRole || role == LabelRole) return items_[static_cast<std::size_t>(index.row())].label;
    if (role == SizeRole) return byte_format::size(items_[static_cast<std::size_t>(index.row())].value_size);
    return {};
}

QHash<int, QByteArray> DataKeySearchModel::roleNames() const { return {{LabelRole, "label"}, {SizeRole, "sizeText"}}; }

void DataKeySearchModel::setItems(std::vector<DataKeySearchItem> items) {
    beginResetModel();
    items_ = std::move(items);
    sortItems();
    endResetModel();
    emit countChanged();
}

void DataKeySearchModel::setSortBySize(bool enabled) {
    if (sort_by_size_ == enabled) return;
    beginResetModel();
    sort_by_size_ = enabled;
    sortItems();
    endResetModel();
    emit sortBySizeChanged();
}

void DataKeySearchModel::sortItems() {
    std::stable_sort(items_.begin(), items_.end(), [this](const auto& lhs, const auto& rhs) {
        if (sort_by_size_ && lhs.value_size != rhs.value_size) return lhs.value_size > rhs.value_size;
        return lhs.key < rhs.key;
    });
}

void DataKeySearchModel::clear() { setItems({}); }

const DataKeySearchItem* DataKeySearchModel::itemAt(int row) const {
    return row >= 0 && row < count() ? &items_[static_cast<std::size_t>(row)] : nullptr;
}
