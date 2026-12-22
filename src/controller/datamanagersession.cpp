#include "controller/datamanagersession.h"

#include <leveldb/iterator.h>

#include <QByteArray>
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QtConcurrent>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include "base/byteformat.h"
#include "bedrock_level.h"
#include "io/documentio.h"
#include "loader/worlddatabase.h"

namespace {
    bool copyToClipboard(const QString& text) {
        auto* clipboard = QGuiApplication::clipboard();
        if (!clipboard) return false;
        clipboard->setText(text);
        return true;
    }
}  // namespace

DataManagerSession::DataManagerSession(QString path, QString worldTitle, QObject* parent)
    : WorkspaceSession(QStringLiteral("dataManager"), std::move(path), std::move(worldTitle), parent) {
    connect(&scan_watcher_, &QFutureWatcher<ScanResult>::finished, this, &DataManagerSession::finishScan);
    connect(&search_watcher_, &QFutureWatcher<SearchResult>::finished, this, &DataManagerSession::finishSearch);
    connect(&export_watcher_, &QFutureWatcher<ExportResult>::finished, this, &DataManagerSession::finishExport);
    connect(&tree_model_, &DataKeyTreeModel::countChanged, this, &DataManagerSession::keyCountChanged);
    nbt_document_.setReadOnly(true);
}

DataManagerSession::~DataManagerSession() { close(); }

bool DataManagerSession::captureContext(int row, bool search_result) {
    context_key_.clear();
    context_label_.clear();
    context_ready_ = false;

    if (search_result) {
        const auto* item = search_model_.itemAt(row);
        if (!item) return false;
        context_key_ = item->key;
        context_label_ = item->label;
    } else {
        const auto entry_index = tree_model_.entryIndex(row);
        if (!entry_index || !index_ || *entry_index >= index_->size()) return false;
        context_key_ = std::string(index_->keyForEntry(*entry_index));
        context_label_ = QString::fromStdString(index_->labelForEntry(*entry_index));
    }
    context_ready_ = true;
    return true;
}

bool DataManagerSession::copyContextKey(bool binary) {
    if (!context_ready_) return false;
    return copyToClipboard(binary ? QString::fromLatin1(byte_format::hex(context_key_)) : context_label_);
}

void DataManagerSession::exportContextValue(const QUrl& destination) {
    if (stop_scan_) return;
    if (exporting_ || destination.isEmpty()) return;
    if (!context_ready_) {
        emit valueExported(destination.toString(), tr("The selected key is unavailable."));
        return;
    }
    const auto level = level_;
    if (!level) {
        emit valueExported(destination.toString(), tr("The world database is not open."));
        return;
    }

    exporting_ = true;
    emit exportStateChanged();
    export_watcher_.setFuture(QtConcurrent::run([this, level, key = context_key_, destination] {
        ExportResult result;
        result.path = destination.toString();
        std::string value;
        if (!level->load_raw(key, value)) {
            result.error = tr("Could not read the selected value.");
            return result;
        }
        const QByteArray bytes(value.data(), static_cast<qsizetype>(value.size()));
        result.error = io::DocumentIo::writeBytes(destination, bytes);
        return result;
    }));
}

void DataManagerSession::finishExport() {
    if (stop_scan_) return;
    const ExportResult result = export_watcher_.result();
    exporting_ = false;
    emit exportStateChanged();
    emit valueExported(result.path, result.error);
}

bool DataManagerSession::selectKey(int row) {
    const auto entry_index = tree_model_.entryIndex(row);
    if (!entry_index || !index_ || *entry_index >= index_->size()) return false;
    return showValueForKey(index_->keyForEntry(*entry_index), QString::fromStdString(index_->labelForEntry(*entry_index)),
                           index_->isNbtEntry(*entry_index));
}

bool DataManagerSession::showValueForKey(std::string_view key, const QString& label, bool nbt_value) {
    if (!level_) return false;

    selected_key_ = label;
    selected_value_error_.clear();
    selected_nbt_available_ = false;
    selected_binary_available_ = false;
    selected_value_.clear();
    hex_model_.clear();

    std::string value;
    const bool read = level_->load_raw(std::string(key), value);
    if (read && nbt_value && !value.empty()) {
        if (auto parsed = parseNbtRoots(value); parsed.ok() && !parsed.roots.empty()) {
            nbt_document_.loadMemory(std::move(parsed.roots), {}, selected_key_);
            selected_nbt_available_ = true;
        }
    }

    if (selected_nbt_available_) {
        nbt_document_.setReadOnly(true);
    } else if (read) {
        selected_binary_available_ = true;
        selected_value_ = std::move(value);
        hex_model_.setValue(&selected_value_);
    } else {
        selected_value_error_ = tr("Could not read the selected value.");
        nbt_document_.loadMemory({}, {}, {});
    }
    emit selectionChanged();
    return selected_nbt_available_;
}

bool DataManagerSession::selectSearchResult(int row) {
    const auto* item = search_model_.itemAt(row);
    return item && showValueForKey(item->key, item->label, item->nbt_value);
}

void DataManagerSession::searchKeys(const QString& text, bool prefix, bool byte_input) {
    if (stop_scan_) return;
    search_error_.clear();
    search_truncated_ = false;

    QByteArray query;
    if (text.trimmed().isEmpty()) {
        search_error_ = tr("Enter a search value.");
    } else if (!byte_input) {
        query = text.toUtf8();
    } else if (auto bytes = byte_format::parseHex(text)) {
        query = std::move(*bytes);
    } else {
        search_error_ = tr("Byte input must contain pairs of hexadecimal digits.");
    }

    if (!search_error_.isEmpty()) {
        stop_search_.store(true, std::memory_order_release);
        pending_search_.reset();
        search_model_.clear();
        emit searchStateChanged();
        return;
    }

    pending_search_ = SearchRequest{std::string(query.constData(), static_cast<std::size_t>(query.size())), prefix};
    stop_search_.store(true, std::memory_order_release);
    if (!search_watcher_.isRunning()) startPendingSearch();
}

void DataManagerSession::clearSearch() {
    stop_search_.store(true, std::memory_order_release);
    pending_search_.reset();
    search_model_.clear();
    search_error_.clear();
    search_truncated_ = false;
    searching_ = false;
    emit searchStateChanged();
}

void DataManagerSession::startPendingSearch() {
    if (!pending_search_) return;
    if (loading_) {
        // finishScan() starts the request once the database is open.
        if (!searching_) {
            searching_ = true;
            emit searchStateChanged();
        }
        return;
    }
    const SearchRequest request = std::move(*pending_search_);
    pending_search_.reset();
    startSearch(request.query, request.prefix);
}

void DataManagerSession::startSearch(std::string query, bool prefix) {
    auto level = level_;
    if (!level) {
        searching_ = false;
        search_error_ = tr("The world database is not open.");
        emit searchStateChanged();
        return;
    }

    stop_search_.store(false, std::memory_order_release);
    searching_ = true;
    emit searchStateChanged();
    search_watcher_.setFuture(QtConcurrent::run([this, level = std::move(level), query = std::move(query), prefix] {
        SearchResult result;
        constexpr std::size_t MAX_RESULTS = 2000;
        auto append = [&](std::string_view key, std::size_t value_size) {
            const auto metadata = DataKeyIndex::classifyKey(key);
            result.items.push_back(
                {std::string(key), QString::fromStdString(DataKeyIndex::labelForKey(key, metadata.category)), metadata.nbt_value,
                 static_cast<std::uint32_t>(std::min<std::size_t>(value_size, std::numeric_limits<std::uint32_t>::max()))});
        };

        if (!prefix) {
            std::string value;
            if (level->load_raw(query, value)) append(query, value.size());
            return result;
        }

        auto* db = level->db();
        if (!db) {
            result.error = tr("The world database is not open.");
            return result;
        }
        std::unique_ptr<leveldb::Iterator> iterator(db->NewIterator(level->bulk_read_options()));
        for (iterator->Seek(query); iterator->Valid(); iterator->Next()) {
            if (stop_search_.load(std::memory_order_acquire)) return result;
            const auto key = iterator->key().ToString();
            const std::string_view key_view(key);
            if (key_view.substr(0, query.size()) != query) break;
            append(key_view, iterator->value().size());
            if (result.items.size() >= MAX_RESULTS) {
                result.truncated = true;
                break;
            }
        }
        if (!iterator->status().ok()) result.error = tr("The database search failed.");
        return result;
    }));
}

void DataManagerSession::finishSearch() {
    if (stop_scan_) return;
    const SearchResult result = search_watcher_.result();
    searching_ = false;
    if (pending_search_) {
        startPendingSearch();
        return;
    }
    if (stop_search_.load(std::memory_order_acquire)) {
        emit searchStateChanged();
        return;
    }
    search_model_.setItems(result.items);
    search_error_ = result.error;
    search_truncated_ = result.truncated;
    emit searchStateChanged();
}

void DataManagerSession::open() {
    if (closing_ || loading_ || level_ || index_) return;
    const auto generation = ++scan_generation_;
    setErrorMessage({});
    scanned_keys_ = 0;
    indexed_keys_ = 0;
    emit scanStatsChanged();
    stop_scan_.store(false, std::memory_order_release);
    setLoading(true);

    const auto xor_settings = world_database::XorSettings::fromSettings(settings());
    scan_watcher_.setFuture(QtConcurrent::run([this, generation, world_path = path(), xor_settings] {
        auto level = std::make_shared<bl::bedrock_level>();
        const auto error = world_database::open(world_path, xor_settings,
                                                [&level, &world_path](const std::string& key, std::shared_ptr<leveldb::Env> env) {
                                                    level->set_xor_key(key, std::move(env));
                                                    return level->open(world_path.toStdString());
                                                });
        if (error != world_database::OpenError::None)
            return ScanResult{false, world_database::errorMessage(error, QFileInfo(world_path).fileName())};

        auto index = std::make_shared<DataKeyIndex>();
        const bool success = index->load(*level, stop_scan_, [this, generation](std::uint64_t scanned, std::uint64_t indexed) {
            QMetaObject::invokeMethod(
                this,
                [this, generation, scanned, indexed] {
                    if (stop_scan_ || generation != scan_generation_) return;
                    scanned_keys_ = scanned;
                    indexed_keys_ = indexed;
                    emit scanStatsChanged();
                },
                Qt::QueuedConnection);
        });
        if (!success) return ScanResult{false, tr("The world database could not be scanned.")};
        return ScanResult{true, {}, std::move(level), std::move(index)};
    }));
}

QFuture<void> DataManagerSession::prepareClose() {
    if (closing_) return draining_;
    closing_ = true;
    stop_scan_.store(true, std::memory_order_release);
    stop_search_.store(true, std::memory_order_release);
    pending_search_.reset();
    // An export already writing its destination must finish before the database closes.
    draining_ = QtFuture::whenAll(scan_watcher_.future(), search_watcher_.future(), export_watcher_.future());
    return draining_;
}

void DataManagerSession::close() {
    prepareClose().waitForFinished();

    std::shared_ptr<bl::bedrock_level> finished_scan_level;
    if (scan_watcher_.isFinished() && scan_watcher_.future().resultCount() > 0) {
        const auto result = scan_watcher_.result();
        if (result.success) finished_scan_level = result.level;
    }
    if (level_) level_->close();
    if (finished_scan_level && finished_scan_level != level_) finished_scan_level->close();
    scan_watcher_.setFuture({});
    search_watcher_.setFuture({});
    export_watcher_.setFuture({});
    draining_ = {};

    exporting_ = false;
    search_model_.clear();
    searching_ = false;
    search_error_.clear();
    search_truncated_ = false;
    emit searchStateChanged();
    level_.reset();
    hex_model_.clear();
    selected_value_.clear();
    selected_key_.clear();
    selected_value_error_.clear();
    selected_nbt_available_ = false;
    selected_binary_available_ = false;
    context_key_.clear();
    context_label_.clear();
    context_ready_ = false;
    nbt_document_.loadMemory({}, {}, {});
    emit selectionChanged();
    tree_model_.clear();
    index_.reset();
    setLoading(false);
    closing_ = false;
}

void DataManagerSession::finishScan() {
    if (stop_scan_ || scan_watcher_.isCanceled()) return;
    setLoading(false);
    const ScanResult result = scan_watcher_.result();
    if (!result.success) {
        setErrorMessage(result.error);
        if (pending_search_ || searching_) {
            pending_search_.reset();
            searching_ = false;
            emit searchStateChanged();
        }
        return;
    }
    level_ = result.level;
    index_ = result.index;
    tree_model_.setIndex(index_.get());
    emit keyCountChanged();
    // A search requested while the scan was running waits for the database.
    startPendingSearch();
}

void DataManagerSession::setLoading(bool loading) {
    if (loading_ == loading) return;
    loading_ = loading;
    emit loadingChanged();
}

void DataManagerSession::setErrorMessage(const QString& message) {
    if (error_message_ == message) return;
    error_message_ = message;
    emit errorMessageChanged();
}
