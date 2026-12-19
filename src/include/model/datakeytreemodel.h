#ifndef BEDROCKMAP_DATAKEYTREEMODEL_H
#define BEDROCKMAP_DATAKEYTREEMODEL_H

#include <QAbstractListModel>
#include <QString>
#include <QVector>
#include <memory>
#include <optional>
#include <vector>

#include "loader/datakeyindex.h"

/// Lazy, paged tree of all raw LevelDB keys. Only expanded branches are
/// materialized; values are never retained or displayed.
class DataKeyTreeModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool sortBySize READ sortBySize WRITE setSortBySize NOTIFY sortBySizeChanged)

   public:
    enum Role {
        KeyRole = Qt::UserRole + 1,
        DepthRole,
        HasChildrenRole,
        ExpandedRole,
        CopyableRole,
        LoadMoreRole,
        SizeRole,
    };
    Q_ENUM(Role)

    explicit DataKeyTreeModel(QObject* parent = nullptr);
    ~DataKeyTreeModel() override;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int count() const { return rowCount(); }
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setIndex(const DataKeyIndex* index);
    void clear();
    [[nodiscard]] bool sortBySize() const { return sort_by_size_; }
    void setSortBySize(bool enabled);
    Q_INVOKABLE bool toggleExpanded(int row);
    [[nodiscard]] std::optional<std::size_t> entryIndex(int row) const;

   signals:
    void countChanged();
    void sortBySizeChanged();

   private:
    enum class Kind { Root, Category, Dimension, Group, Entry, LoadMore };

    /// A branch child that has been ordered but not yet materialized.
    struct BranchSpec {
        QString label;
        DataKeyRange range;
        std::int32_t dimension{0};
        std::uint64_t value_size{0};
    };

    struct Node {
        Kind kind{Kind::Root};
        Node* parent{nullptr};
        std::vector<std::unique_ptr<Node>> children;
        DataKeyCategory category{DataKeyCategory::Unknown};
        std::int32_t dimension{0};
        /// Entries covered by this node, or the entry itself for Kind::Entry.
        DataKeyRange range;
        QString label;
        std::uint64_t total_value_size{0};
        bool expanded{false};
        bool loaded{false};
        bool has_more{false};

        // Paging state, prepared on first expansion.
        bool order_ready{false};
        std::size_t next_child{0};
        std::vector<BranchSpec> branches;
        /// Size-sorted entry positions; empty means range order.
        std::vector<std::uint32_t> entry_order;
    };

    static constexpr std::size_t CHILD_PAGE_SIZE = 500;

    [[nodiscard]] bool hasBranches(const Node* node) const;
    [[nodiscard]] std::size_t childCount(const Node* node) const;
    void prepareOrder(Node* node);
    void appendPage(Node* node);
    void refreshVisible();
    void collectVisible(Node* node, QVector<Node*>& rows) const;
    [[nodiscard]] int depthOf(const Node* node) const;
    [[nodiscard]] Node* nodeAt(int row) const;

    const DataKeyIndex* index_{nullptr};
    std::unique_ptr<Node> root_;
    QVector<Node*> visible_;
    bool sort_by_size_{false};
};

#endif  // BEDROCKMAP_DATAKEYTREEMODEL_H
