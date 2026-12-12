#ifndef BEDROCKMAP_RECORDFILTERMODEL_H
#define BEDROCKMAP_RECORDFILTERMODEL_H

#include <QAbstractItemModel>
#include <QAbstractListModel>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVector>

/// Filtered view over a flat record list. Plain text matches a case-folded
/// label substring; regex mode matches case-insensitively and an invalid
/// expression matches nothing. Filter edits are debounced; source changes are
/// applied immediately. The source index of a row is its position in the
/// unfiltered list. Subclasses supply the records and the current record.
class RecordFilterModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterChanged)
    Q_PROPERTY(bool filterRegex READ filterRegex WRITE setFilterRegex NOTIFY filterChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString currentIcon READ currentIcon NOTIFY currentIconChanged)

   public:
    enum Role {
        LabelRole = Qt::UserRole + 1,
        IconRole,
        SourceIndexRole,
    };
    Q_ENUM(Role)

    explicit RecordFilterModel(QObject* parent = nullptr);

    [[nodiscard]] QString filterText() const { return filter_text_; }
    void setFilterText(const QString& text);
    [[nodiscard]] bool filterRegex() const { return filter_regex_; }
    void setFilterRegex(bool enable);

    [[nodiscard]] int count() const { return static_cast<int>(filtered_indices_.size()); }
    /// Filtered row of the current record, or -1 when it is filtered out.
    [[nodiscard]] int currentIndex() const { return filtered_indices_.indexOf(current_source_index_); }
    [[nodiscard]] QString currentIcon() const;
    [[nodiscard]] int currentSourceIndex() const { return current_source_index_; }
    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] Q_INVOKABLE int sourceIndexAt(int filteredIndex) const;
    [[nodiscard]] Q_INVOKABLE QString iconAt(int filteredIndex) const;
    /// {text, value} entries of the visible rows, value being the source index.
    [[nodiscard]] Q_INVOKABLE QVariantList dialogItems() const;
    /// Applies a pending filter edit immediately.
    Q_INVOKABLE void flushFilter();

   signals:
    void filterChanged();
    void countChanged();
    void currentIndexChanged();
    void currentIconChanged();

   protected:
    struct SourceEntry {
        QString label;
        QString icon;
        QString search_text;
    };

    /// Replaces the source records and refilters them immediately.
    void setSourceEntries(QVector<SourceEntry> entries);
    void setCurrentSourceIndex(int index);
    [[nodiscard]] static SourceEntry makeEntry(QString label, QString icon);

   private:
    void rebuildFilter();
    void updateCurrentIndex();

    QString filter_text_;
    bool filter_regex_{false};
    QVector<SourceEntry> source_entries_;
    QVector<int> filtered_indices_;
    QTimer filter_timer_;
    int current_source_index_{-1};
    int current_filtered_index_{-1};
};

/// RecordFilterModel over any list model that exposes "label" and, optionally,
/// "itemIcon" roles. The current record is set by the host.
class RecordListFilterModel : public RecordFilterModel {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(int currentSourceIndex READ currentSourceIndex WRITE setCurrentSourceIndex NOTIFY currentSourceIndexChanged)

   public:
    explicit RecordListFilterModel(QObject* parent = nullptr);

    [[nodiscard]] QAbstractItemModel* sourceModel() const { return source_; }
    void setSourceModel(QAbstractItemModel* model);
    void setCurrentSourceIndex(int index);

   signals:
    void sourceModelChanged();
    void currentSourceIndexChanged();

   private:
    void rebuildSourceEntries();

    QPointer<QAbstractItemModel> source_;
};

#endif  // BEDROCKMAP_RECORDFILTERMODEL_H
