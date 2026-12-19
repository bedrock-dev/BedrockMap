#include "model/datakeytreemodel.h"

#include <algorithm>
#include <string>

#include "base/byteformat.h"
#include "bedrock_key.h"

namespace {
    [[nodiscard]] QString categoryTitle(DataKeyCategory category) {
        switch (category) {
            case DataKeyCategory::Chunks:
                return QStringLiteral("chunks");
            case DataKeyCategory::Villages:
                return QStringLiteral("villages");
            case DataKeyCategory::Players:
                return QStringLiteral("players");
            case DataKeyCategory::MapItems:
                return QStringLiteral("map items");
            case DataKeyCategory::Structures:
                return QStringLiteral("structures");
            case DataKeyCategory::RealmsStoriesData:
                return QStringLiteral("RealmsStoriesData");
            case DataKeyCategory::TickingAreas:
                return QStringLiteral("ticking areas");
            case DataKeyCategory::Actors:
                return QStringLiteral("actors");
            case DataKeyCategory::Others:
                return QStringLiteral("others");
            case DataKeyCategory::CustomDimensions:
                return QStringLiteral("custom dimensions");
            case DataKeyCategory::Unknown:
            case DataKeyCategory::Count:
                break;
        }
        return QStringLiteral("unknown");
    }

    /// Chunks and villages are grouped by dimension, then by chunk or village.
    [[nodiscard]] bool hasHierarchy(DataKeyCategory category) noexcept {
        return category == DataKeyCategory::Chunks || category == DataKeyCategory::Villages;
    }
}  // namespace

DataKeyTreeModel::DataKeyTreeModel(QObject* parent) : QAbstractListModel(parent) {
    root_ = std::make_unique<Node>();
    root_->expanded = true;
}

DataKeyTreeModel::~DataKeyTreeModel() = default;

void DataKeyTreeModel::setIndex(const DataKeyIndex* index) {
    index_ = index;
    root_ = std::make_unique<Node>();
    root_->expanded = true;

    for (std::size_t i = 0; index_ && i < DATA_KEY_CATEGORY_COUNT; ++i) {
        const auto category = static_cast<DataKeyCategory>(i);
        const auto count = index_->categoryCount(category);
        if (count == 0) continue;
        auto child = std::make_unique<Node>();
        child->kind = Kind::Category;
        child->parent = root_.get();
        child->category = category;
        child->range = index_->categoryRange(category);
        child->label = QStringLiteral("%1 (%2)").arg(categoryTitle(category)).arg(count);
        child->total_value_size = index_->categoryValueSize(category);
        root_->children.push_back(std::move(child));
    }
    if (sort_by_size_) {
        std::stable_sort(root_->children.begin(), root_->children.end(),
                         [](const auto& lhs, const auto& rhs) { return lhs->total_value_size > rhs->total_value_size; });
    }

    beginResetModel();
    visible_.clear();
    collectVisible(root_.get(), visible_);
    endResetModel();
    emit countChanged();
}

void DataKeyTreeModel::clear() { setIndex(nullptr); }

void DataKeyTreeModel::setSortBySize(bool enabled) {
    if (sort_by_size_ == enabled) return;
    sort_by_size_ = enabled;
    emit sortBySizeChanged();
    setIndex(index_);
}

int DataKeyTreeModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(visible_.size()); }

QHash<int, QByteArray> DataKeyTreeModel::roleNames() const {
    return {{KeyRole, "key"},           {DepthRole, "depth"},       {HasChildrenRole, "hasChildren"},
            {ExpandedRole, "expanded"}, {CopyableRole, "copyable"}, {LoadMoreRole, "loadMore"},
            {SizeRole, "sizeText"}};
}

QVariant DataKeyTreeModel::data(const QModelIndex& index, int role) const {
    const auto* node = nodeAt(index.row());
    if (!node) return {};
    switch (role) {
        case KeyRole:
            return node->label;
        case DepthRole:
            return depthOf(node);
        case HasChildrenRole:
            return node->kind != Kind::Entry && node->kind != Kind::LoadMore && (!node->loaded || !node->children.empty());
        case ExpandedRole:
            return node->expanded;
        case CopyableRole:
            return node->kind == Kind::Entry;
        case LoadMoreRole:
            return node->kind == Kind::LoadMore;
        case SizeRole:
            return byte_format::size(node->total_value_size);
        default:
            return {};
    }
}

std::optional<std::size_t> DataKeyTreeModel::entryIndex(int row) const {
    const auto* node = nodeAt(row);
    return node && node->kind == Kind::Entry ? std::optional<std::size_t>(node->range.first) : std::nullopt;
}

bool DataKeyTreeModel::hasBranches(const Node* node) const {
    return (node->kind == Kind::Category && hasHierarchy(node->category)) || node->kind == Kind::Dimension;
}

std::size_t DataKeyTreeModel::childCount(const Node* node) const {
    return hasBranches(node) ? node->branches.size() : node->range.second - node->range.first;
}

void DataKeyTreeModel::prepareOrder(Node* node) {
    if (!index_ || node->order_ready) return;
    node->order_ready = true;
    const auto& entries = index_->entries();

    if (node->kind == Kind::Category && hasHierarchy(node->category)) {
        for (const auto& [dimension, value_size] : index_->dimensionSizes(node->category)) {
            node->branches.push_back(
                {QStringLiteral("dim %1").arg(dimension), index_->dimensionRange(node->category, dimension), dimension, value_size});
        }
    } else if (node->kind == Kind::Dimension) {
        // Groups are contiguous: chunks are sorted by position and village
        // keys by name, which starts with the village UUID.
        std::string current_village;
        for (std::size_t i = node->range.first; i < node->range.second; ++i) {
            const auto& entry = entries[i];
            bool starts_group = node->branches.empty();
            QString label;
            if (node->category == DataKeyCategory::Chunks) {
                const auto& first = entries[starts_group ? i : node->branches.back().range.first];
                starts_group = starts_group || first.group_x != entry.group_x || first.group_z != entry.group_z;
                if (starts_group) label = QStringLiteral("chunk %1,%2").arg(entry.group_x).arg(entry.group_z);
            } else {
                auto uuid = bl::village_key::parse(index_->keyForEntry(i)).uuid;
                starts_group = starts_group || uuid != current_village;
                if (starts_group) {
                    label = QStringLiteral("village %1").arg(QString::fromStdString(uuid));
                    current_village = std::move(uuid);
                }
            }
            if (starts_group) node->branches.push_back({std::move(label), {i, i}, node->dimension, 0});
            auto& group = node->branches.back();
            group.range.second = i + 1;
            group.value_size += entry.value_size;
        }
    } else if (sort_by_size_) {
        node->entry_order.reserve(node->range.second - node->range.first);
        for (auto i = node->range.first; i < node->range.second; ++i) node->entry_order.push_back(static_cast<std::uint32_t>(i));
        // Ties keep key order because the range is already key-sorted.
        std::stable_sort(node->entry_order.begin(), node->entry_order.end(),
                         [&entries](std::uint32_t lhs, std::uint32_t rhs) { return entries[lhs].value_size > entries[rhs].value_size; });
    }

    if (sort_by_size_) {
        std::stable_sort(node->branches.begin(), node->branches.end(),
                         [](const auto& lhs, const auto& rhs) { return lhs.value_size > rhs.value_size; });
    }
}

void DataKeyTreeModel::appendPage(Node* node) {
    if (!index_) return;
    prepareOrder(node);

    // Keep the existing "load more" row object so the view sees only inserts.
    std::unique_ptr<Node> load_more;
    if (!node->children.empty() && node->children.back()->kind == Kind::LoadMore) {
        load_more = std::move(node->children.back());
        node->children.pop_back();
    }

    const auto count = childCount(node);
    const auto end = std::min(count, node->next_child + CHILD_PAGE_SIZE);
    const auto child_kind = node->kind == Kind::Category && hasHierarchy(node->category) ? Kind::Dimension
                            : node->kind == Kind::Dimension                              ? Kind::Group
                                                                                         : Kind::Entry;
    for (auto position = node->next_child; position < end; ++position) {
        auto child = std::make_unique<Node>();
        child->kind = child_kind;
        child->parent = node;
        child->category = node->category;
        if (child_kind == Kind::Entry) {
            const std::size_t i = node->entry_order.empty() ? node->range.first + position : node->entry_order[position];
            child->range = {i, i + 1};
            child->label = QString::fromStdString(index_->labelForEntry(i));
            child->total_value_size = index_->entries()[i].value_size;
        } else {
            const auto& branch = node->branches[position];
            child->dimension = branch.dimension;
            child->range = branch.range;
            child->label = branch.label;
            child->total_value_size = branch.value_size;
        }
        node->children.push_back(std::move(child));
    }
    node->next_child = end;
    node->loaded = true;
    node->has_more = end < count;

    if (node->has_more) {
        if (!load_more) {
            load_more = std::make_unique<Node>();
            load_more->kind = Kind::LoadMore;
            load_more->parent = node;
            load_more->label = tr("load more…");
        }
        node->children.push_back(std::move(load_more));
    }
}

int DataKeyTreeModel::depthOf(const Node* node) const {
    int depth = -1;
    for (; node; node = node->parent) ++depth;
    return depth;
}

DataKeyTreeModel::Node* DataKeyTreeModel::nodeAt(int row) const { return row >= 0 && row < visible_.size() ? visible_[row] : nullptr; }

void DataKeyTreeModel::collectVisible(Node* node, QVector<Node*>& rows) const {
    for (const auto& child : node->children) {
        rows.push_back(child.get());
        if (child->expanded) collectVisible(child.get(), rows);
    }
}

void DataKeyTreeModel::refreshVisible() {
    QVector<Node*> next;
    collectVisible(root_.get(), next);

    // Only one contiguous block changes per toggle; diff it by node identity.
    const qsizetype old_size = visible_.size();
    const qsizetype new_size = next.size();
    qsizetype prefix = 0;
    while (prefix < old_size && prefix < new_size && visible_[prefix] == next[prefix]) ++prefix;
    qsizetype suffix = 0;
    while (suffix < old_size - prefix && suffix < new_size - prefix && visible_[old_size - 1 - suffix] == next[new_size - 1 - suffix])
        ++suffix;
    const int first = static_cast<int>(prefix);
    const int removed = static_cast<int>(old_size - prefix - suffix);
    const int inserted = static_cast<int>(new_size - prefix - suffix);

    if (removed > 0) {
        beginRemoveRows({}, first, first + removed - 1);
        visible_.remove(prefix, removed);
        endRemoveRows();
    }
    if (inserted > 0) beginInsertRows({}, first, first + inserted - 1);
    visible_ = std::move(next);
    if (inserted > 0) endInsertRows();
    if (old_size != new_size) emit countChanged();
}

bool DataKeyTreeModel::toggleExpanded(int row) {
    Node* node = nodeAt(row);
    if (!node) return false;
    if (node->kind == Kind::LoadMore) {
        appendPage(node->parent);
        refreshVisible();
        return true;
    }
    if (!node->loaded) appendPage(node);
    if (node->children.empty()) return false;
    node->expanded = !node->expanded;
    refreshVisible();
    emit dataChanged(index(row), index(row), {ExpandedRole});
    return true;
}
