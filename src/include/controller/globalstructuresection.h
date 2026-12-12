#ifndef BEDROCKMAP_GLOBALSTRUCTURESECTION_H
#define BEDROCKMAP_GLOBALSTRUCTURESECTION_H

#include <QAbstractListModel>
#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "controller/blockvolumecontroller.h"
#include "controller/globaldatasection.h"

class AppContext;

struct StructureRecord {
    std::string key;
    QByteArray raw;
    QString label;
    bool dirty{false};
    bool persisted{false};
};

/// Flat record list for global structure templates. Values remain raw bytes.
/// Row order is the source index used by the section; views filter it through
/// RecordListFilterModel.
class StructureRecordModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

   public:
    enum Role {
        LabelRole = Qt::UserRole + 1,
        IconRole,
    };
    Q_ENUM(Role)

    explicit StructureRecordModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int count() const { return static_cast<int>(records_.size()); }
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /// Replaces all records; they are treated as already stored in the world.
    void setRecords(std::vector<StructureRecord> records);
    [[nodiscard]] const StructureRecord* recordAt(int row) const;
    [[nodiscard]] int indexOfKey(const std::string& key) const;
    /// True for live keys and for keys whose deletion is not saved yet.
    [[nodiscard]] bool containsKey(const std::string& key) const;
    int appendRecord(std::string key, QByteArray raw, QString label);
    bool replaceRaw(int row, QByteArray raw);
    bool removeRecords(const QList<int>& rows);
    [[nodiscard]] bool isDirty() const;
    void collectChanges(std::unordered_map<std::string, std::string>& changes) const;
    void markPersisted();

   signals:
    void countChanged();
    void dirtyChanged();

   private:
    std::vector<StructureRecord> records_;
    std::unordered_set<std::string> deleted_keys_;
};

/// Global structure templates, kept as raw mcstructure bytes and previewed
/// through a block-volume controller.
class GlobalStructureSection final : public GlobalDataSection {
    Q_OBJECT
    Q_PROPERTY(StructureRecordModel* records READ records CONSTANT)
    Q_PROPERTY(BlockVolumeController* structurePreview READ structurePreview CONSTANT)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString currentLabel READ currentLabel NOTIFY currentIndexChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

   public:
    GlobalStructureSection(std::vector<std::pair<std::string, QByteArray>> records, AppContext& context, QObject* parent = nullptr);

    [[nodiscard]] int count() const override { return records_.count(); }
    [[nodiscard]] StructureRecordModel* records() { return &records_; }
    [[nodiscard]] BlockVolumeController* structurePreview() { return structure_preview_.get(); }
    [[nodiscard]] int currentIndex() const { return current_index_; }
    [[nodiscard]] QString currentLabel() const;
    [[nodiscard]] bool isDirty() const override { return records_.isDirty(); }
    [[nodiscard]] QString lastError() const { return last_error_; }

    Q_INVOKABLE void selectItem(int index);
    Q_INVOKABLE bool importStructure(const QUrl& url);
    Q_INVOKABLE bool replaceCurrentStructure(const QUrl& url);
    Q_INVOKABLE bool exportCurrentStructure(const QUrl& url);
    Q_INVOKABLE bool exportItems(const QList<int>& indices, const QUrl& url);
    Q_INVOKABLE bool removeItems(const QList<int>& indices);
    bool collectLevelDbChanges(std::unordered_map<std::string, std::string>& changes, QString& error) override;
    void markPersisted() override;

   signals:
    void currentIndexChanged();
    void lastErrorChanged();

   private:
    [[nodiscard]] static QString labelForKey(const std::string& key);
    [[nodiscard]] std::string uniqueKeyForFile(const QUrl& url) const;
    [[nodiscard]] bool readAndValidate(const QUrl& url, QByteArray& raw);
    void setCurrent(int index);
    void reloadPreview();
    void setLastError(const QString& error);

    StructureRecordModel records_;
    std::unique_ptr<BlockVolumeController> structure_preview_;
    int current_index_{-1};
    QString last_error_;
};

#endif  // BEDROCKMAP_GLOBALSTRUCTURESECTION_H
