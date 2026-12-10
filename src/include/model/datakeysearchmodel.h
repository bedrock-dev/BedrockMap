#ifndef BEDROCKMAP_DATAKEYSEARCHMODEL_H
#define BEDROCKMAP_DATAKEYSEARCHMODEL_H

#include <QAbstractListModel>
#include <QString>
#include <cstdint>
#include <string>
#include <vector>

struct DataKeySearchItem {
    std::string key;
    QString label;
    bool nbt_value{false};
    std::uint32_t value_size{0};
};

class DataKeySearchModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool sortBySize READ sortBySize WRITE setSortBySize NOTIFY sortBySizeChanged)

   public:
    enum Role { LabelRole = Qt::UserRole + 1, SizeRole };
    Q_ENUM(Role)

    explicit DataKeySearchModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int count() const { return static_cast<int>(items_.size()); }
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setItems(std::vector<DataKeySearchItem> items);
    [[nodiscard]] bool sortBySize() const { return sort_by_size_; }
    void setSortBySize(bool enabled);
    void clear();
    [[nodiscard]] const DataKeySearchItem* itemAt(int row) const;

   signals:
    void countChanged();
    void sortBySizeChanged();

   private:
    void sortItems();

    std::vector<DataKeySearchItem> items_;
    bool sort_by_size_{false};
};

#endif  // BEDROCKMAP_DATAKEYSEARCHMODEL_H
