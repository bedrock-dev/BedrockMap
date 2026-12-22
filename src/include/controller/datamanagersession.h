#ifndef BEDROCKMAP_DATAMANAGERSESSION_H
#define BEDROCKMAP_DATAMANAGERSESSION_H

#include <QFutureWatcher>
#include <QString>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "controller/nbtdocumentcontroller.h"
#include "controller/workspacesession.h"
#include "loader/datakeyindex.h"
#include "model/datakeysearchmodel.h"
#include "model/datakeytreemodel.h"
#include "model/datavaluehexmodel.h"

namespace bl {
    class bedrock_level;
}

/// Read-only LevelDB key browser for one world.
class DataManagerSession final : public WorkspaceSession {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* model READ model CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(qulonglong scannedKeys READ scannedKeys NOTIFY scanStatsChanged)
    Q_PROPERTY(qulonglong indexedKeys READ indexedKeys NOTIFY scanStatsChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int keyCount READ keyCount NOTIFY keyCountChanged)
    Q_PROPERTY(qulonglong totalKeys READ totalKeys NOTIFY keyCountChanged)
    Q_PROPERTY(NbtDocumentController* nbtDocument READ nbtDocument CONSTANT)
    Q_PROPERTY(QString selectedKey READ selectedKey NOTIFY selectionChanged)
    Q_PROPERTY(bool selectedNbtAvailable READ selectedNbtAvailable NOTIFY selectionChanged)
    Q_PROPERTY(bool selectedBinaryAvailable READ selectedBinaryAvailable NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedValueError READ selectedValueError NOTIFY selectionChanged)
    Q_PROPERTY(QAbstractItemModel* hexModel READ hexModel CONSTANT)
    Q_PROPERTY(int selectedValueSize READ selectedValueSize NOTIFY selectionChanged)
    Q_PROPERTY(QAbstractItemModel* searchModel READ searchModel CONSTANT)
    Q_PROPERTY(bool searching READ searching NOTIFY searchStateChanged)
    Q_PROPERTY(QString searchError READ searchError NOTIFY searchStateChanged)
    Q_PROPERTY(bool searchTruncated READ searchTruncated NOTIFY searchStateChanged)
    Q_PROPERTY(int searchResultCount READ searchResultCount NOTIFY searchStateChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportStateChanged)

   public:
    DataManagerSession(QString path, QString worldTitle, QObject* parent = nullptr);
    ~DataManagerSession() override;

    [[nodiscard]] QAbstractItemModel* model() { return &tree_model_; }
    [[nodiscard]] bool loading() const { return loading_; }
    [[nodiscard]] qulonglong scannedKeys() const { return scanned_keys_; }
    [[nodiscard]] qulonglong indexedKeys() const { return indexed_keys_; }
    [[nodiscard]] QString errorMessage() const { return error_message_; }
    [[nodiscard]] int keyCount() const { return tree_model_.count(); }
    [[nodiscard]] qulonglong totalKeys() const { return index_ ? index_->size() : 0; }
    [[nodiscard]] NbtDocumentController* nbtDocument() { return &nbt_document_; }
    [[nodiscard]] QString selectedKey() const { return selected_key_; }
    [[nodiscard]] bool selectedNbtAvailable() const { return selected_nbt_available_; }
    [[nodiscard]] bool selectedBinaryAvailable() const { return selected_binary_available_; }
    [[nodiscard]] QString selectedValueError() const { return selected_value_error_; }
    [[nodiscard]] QAbstractItemModel* hexModel() { return &hex_model_; }
    [[nodiscard]] int selectedValueSize() const { return static_cast<int>(selected_value_.size()); }
    [[nodiscard]] QAbstractItemModel* searchModel() { return &search_model_; }
    [[nodiscard]] bool searching() const { return searching_; }
    [[nodiscard]] QString searchError() const { return search_error_; }
    [[nodiscard]] bool searchTruncated() const { return search_truncated_; }
    [[nodiscard]] int searchResultCount() const { return search_model_.count(); }
    [[nodiscard]] bool exporting() const { return exporting_; }
    Q_INVOKABLE bool toggleKey(int row) { return tree_model_.toggleExpanded(row); }
    Q_INVOKABLE bool captureContext(int row, bool search_result);
    Q_INVOKABLE bool copyContextKey(bool binary);
    Q_INVOKABLE void exportContextValue(const QUrl& destination);
    Q_INVOKABLE bool selectKey(int row);
    Q_INVOKABLE bool selectSearchResult(int row);
    Q_INVOKABLE void searchKeys(const QString& text, bool prefix, bool byte_input);
    Q_INVOKABLE void clearSearch();
    Q_INVOKABLE void setSearchSortBySize(bool enabled) { search_model_.setSortBySize(enabled); }
    Q_INVOKABLE void setTreeSortBySize(bool enabled) { tree_model_.setSortBySize(enabled); }
    Q_INVOKABLE void setHexBytesPerRow(int bytes) { hex_model_.setBytesPerRow(bytes); }

    Q_INVOKABLE void open() override;
    QFuture<void> prepareClose() override;
    Q_INVOKABLE void close() override;

   signals:
    void loadingChanged();
    void scanStatsChanged();
    void errorMessageChanged();
    void keyCountChanged();
    void selectionChanged();
    void searchStateChanged();
    void exportStateChanged();
    void valueExported(const QString& path, const QString& error);

   private:
    void finishScan();
    void finishSearch();
    void finishExport();
    void startPendingSearch();
    void startSearch(std::string query, bool prefix);
    bool showValueForKey(std::string_view key, const QString& label, bool nbt_value);
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);

    struct ScanResult {
        bool success{false};
        QString error;
        std::shared_ptr<bl::bedrock_level> level;
        std::shared_ptr<DataKeyIndex> index;
    };

    struct SearchRequest {
        std::string query;
        bool prefix{false};
    };

    struct SearchResult {
        std::vector<DataKeySearchItem> items;
        QString error;
        bool truncated{false};
    };

    struct ExportResult {
        QString path;
        QString error;
    };

    std::shared_ptr<bl::bedrock_level> level_;
    std::shared_ptr<DataKeyIndex> index_;
    DataKeyTreeModel tree_model_;
    DataValueHexModel hex_model_;
    DataKeySearchModel search_model_;
    NbtDocumentController nbt_document_;
    QFutureWatcher<ScanResult> scan_watcher_;
    QFutureWatcher<SearchResult> search_watcher_;
    QFutureWatcher<ExportResult> export_watcher_;
    QFuture<void> draining_;
    quint64 scan_generation_{0};
    bool closing_{false};
    std::atomic_bool stop_scan_{false};
    std::atomic_bool stop_search_{false};
    bool loading_{false};
    qulonglong scanned_keys_{0};
    qulonglong indexed_keys_{0};
    QString error_message_;
    QString selected_key_;
    QString selected_value_error_;
    std::string selected_value_;
    bool selected_nbt_available_{false};
    bool selected_binary_available_{false};
    std::string context_key_;
    QString context_label_;
    bool context_ready_{false};
    bool searching_{false};
    bool exporting_{false};
    bool search_truncated_{false};
    QString search_error_;
    std::optional<SearchRequest> pending_search_;
};

#endif  // BEDROCKMAP_DATAMANAGERSESSION_H
