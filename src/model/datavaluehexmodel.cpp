#include "model/datavaluehexmodel.h"

#include <algorithm>
#include <cstddef>
#include <string_view>

#include "base/byteformat.h"

DataValueHexModel::DataValueHexModel(QObject* parent) : QAbstractListModel(parent) {}

void DataValueHexModel::setValue(const std::string* value) {
    beginResetModel();
    value_ = value;
    endResetModel();
    emit countChanged();
}

void DataValueHexModel::setBytesPerRow(int bytes) {
    bytes = bytes == 16 ? 16 : 8;
    if (bytes_per_row_ == bytes) return;
    beginResetModel();
    bytes_per_row_ = bytes;
    endResetModel();
    emit bytesPerRowChanged();
    emit countChanged();
}

void DataValueHexModel::clear() { setValue(nullptr); }

int DataValueHexModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid() || !value_) return 0;
    return static_cast<int>((value_->size() + bytes_per_row_ - 1) / bytes_per_row_);
}

QHash<int, QByteArray> DataValueHexModel::roleNames() const { return {{OffsetRole, "offset"}, {HexRole, "hex"}}; }

QVariant DataValueHexModel::data(const QModelIndex& index, int role) const {
    if (!value_ || !index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const auto offset = static_cast<std::size_t>(index.row()) * bytes_per_row_;
    if (role == OffsetRole) return QStringLiteral("%1").arg(static_cast<qulonglong>(offset), 8, 16, QLatin1Char('0')).toUpper();
    if (role != HexRole) return {};

    const auto length = std::min<std::size_t>(bytes_per_row_, value_->size() - offset);
    return QString::fromLatin1(byte_format::hex(std::string_view(*value_).substr(offset, length)));
}
