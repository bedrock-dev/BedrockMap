#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QMutex>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVector>
#include <QtLogging>

#include "loguru/loguru.hpp"

class LogModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int minimumLevel READ minimumLevel WRITE setMinimumLevel NOTIFY filterChanged)
    Q_PROPERTY(bool showPrefix READ showPrefix WRITE setShowPrefix NOTIFY showPrefixChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int storedCount READ storedCount NOTIFY countChanged)
    Q_PROPERTY(qulonglong omittedCount READ omittedCount NOTIFY countChanged)
    Q_PROPERTY(QString logFile READ logFile CONSTANT)
    Q_PROPERTY(QStringList historicalLogs READ historicalLogs NOTIFY historicalLogsChanged)
    Q_PROPERTY(bool viewingHistory READ viewingHistory NOTIFY viewChanged)
    Q_PROPERTY(QString viewFileName READ viewFileName NOTIFY viewChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString viewHtml READ viewHtml NOTIFY displayChanged)

   public:
    enum Role { TextRole = Qt::UserRole + 1, SeverityRole };
    explicit LogModel(int& argc, char** argv, QObject* parent = nullptr);
    ~LogModel() override;
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString filter() const { return filter_; }
    int minimumLevel() const { return minimum_level_; }
    bool showPrefix() const { return show_prefix_; }
    int count() const { return visible_.size(); }
    int storedCount() const { return entries_.size(); }
    qulonglong omittedCount() const { return omitted_count_; }
    QString logFile() const { return log_file_; }
    QStringList historicalLogs() const;
    bool viewingHistory() const { return viewing_history_; }
    QString viewFileName() const;
    QString error() const { return error_; }
    QString viewHtml() const;
    void setFilter(const QString& text);
    void setMinimumLevel(int level);
    void setShowPrefix(bool show);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void copyAll();
    Q_INVOKABLE void copyText(const QString& text);
    Q_INVOKABLE bool save(const QUrl& destination);
    Q_INVOKABLE void refreshHistoricalLogs();
    Q_INVOKABLE bool openHistoricalLog(int index);
    Q_INVOKABLE void showCurrentLog();
    Q_INVOKABLE void clearHistoricalLogs();

   signals:
    void filterChanged();
    void showPrefixChanged();
    void displayChanged();
    void countChanged();
    void errorChanged();
    void historicalLogsChanged();
    void viewChanged();

   private:
    struct Entry {
        QString text;
        qsizetype prefixLength;
        int severity;
    };
    struct HistoricalLogFile {
        QString path;
        QString displayTime;
    };
    static constexpr int MaxEntries = 10000;
    static void receive(void* userData, const loguru::Message& message);
    void drain();
    bool matches(const Entry& entry) const;
    void rebuild();
    void rebuildDisplayHtml();
    void rebuildHistoricalHtml();
    [[nodiscard]] static QList<Entry> parseHistoricalEntries(const QString& content);
    [[nodiscard]] QList<Entry> filteredEntries(const QList<Entry>& entries) const;
    [[nodiscard]] QString renderEntriesHtml(const QList<Entry>& entries) const;
    [[nodiscard]] QString snapshotEntries(const QList<Entry>& entries, bool complete) const;
    QString displayText(const Entry& entry) const;
    QString entryHtml(const Entry& entry) const;
    QString snapshot(bool complete = false) const;
    QMutex pending_mutex_;
    QList<Entry> pending_;
    qulonglong pending_omitted_{0};
    QList<Entry> entries_;
    QList<Entry> visible_;
    QTimer timer_;
    QString filter_;
    int minimum_level_{1};
    bool show_prefix_{false};
    qulonglong omitted_count_{0};
    QString log_file_;
    QVector<HistoricalLogFile> historical_files_;
    bool viewing_history_{false};
    QList<Entry> historical_entries_;
    QString historical_path_;
    QString historical_html_;
    QString error_;
    QString display_html_;
    QtMessageHandler previous_handler_{nullptr};
};
