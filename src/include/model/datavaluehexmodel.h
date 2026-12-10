#ifndef BEDROCKMAP_DATAVALUEHEXMODEL_H
#define BEDROCKMAP_DATAVALUEHEXMODEL_H

#include <QAbstractListModel>
#include <QString>
#include <string>

/// Read-only hexadecimal rows for the currently selected LevelDB value.
class DataValueHexModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int bytesPerRow READ bytesPerRow NOTIFY bytesPerRowChanged)

   public:
    enum Role {
        OffsetRole = Qt::UserRole + 1,
        HexRole,
    };
    Q_ENUM(Role)

    explicit DataValueHexModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int count() const { return rowCount(); }
    [[nodiscard]] int bytesPerRow() const { return bytes_per_row_; }
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setValue(const std::string* value);
    void setBytesPerRow(int bytes);
    void clear();

   signals:
    void countChanged();
    void bytesPerRowChanged();

   private:
    const std::string* value_{nullptr};
    int bytes_per_row_{8};
};

#endif  // BEDROCKMAP_DATAVALUEHEXMODEL_H
