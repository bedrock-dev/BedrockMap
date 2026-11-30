#include "model/logmodel.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#ifdef Q_OS_ANDROID
#include <android/log.h>

#include <QJniEnvironment>
#include <QJniObject>
#endif

#include "base/apppaths.h"
#include "base/platform.h"
#include "io/documentio.h"

namespace {
    constexpr auto CallbackId = "bedrockmap-log-tab";
    static constexpr int RetainedLogFileCount = 20;
    static constexpr qint64 MaxHistoricalLogBytes = 8 * 1024 * 1024;

    void pruneOldLogFiles(const QString& directory) {
        const QDir logDirectory(directory);
        auto files = logDirectory.entryInfoList(QStringList{QStringLiteral("*.log")}, QDir::Files | QDir::NoSymLinks, QDir::NoSort);
        std::sort(files.begin(), files.end(), [](const QFileInfo& left, const QFileInfo& right) {
            if (left.lastModified() != right.lastModified()) return left.lastModified() > right.lastModified();
            return left.fileName() > right.fileName();
        });
        for (qsizetype index = RetainedLogFileCount; index < files.size(); ++index)
            static_cast<void>(QFile::remove(files.at(index).absoluteFilePath()));
    }

#ifdef Q_OS_ANDROID
    void onAndroidLogMessage(JNIEnv*, jclass, jint priority, jstring tag, jstring message) {
        const auto verbosity = priority >= ANDROID_LOG_ERROR  ? loguru::Verbosity_ERROR
                               : priority >= ANDROID_LOG_WARN ? loguru::Verbosity_WARNING
                               : priority >= ANDROID_LOG_INFO ? loguru::Verbosity_INFO
                                                              : loguru::Verbosity{1};
        const auto nativeTag = QJniObject(tag).toString().toUtf8();
        const auto nativeMessage = QJniObject(message).toString().toUtf8();
        loguru::log(verbosity, "Android", 0, "[%s] %s", nativeTag.constData(), nativeMessage.constData());
    }
#endif

    void qtMessage(QtMsgType type, const QMessageLogContext& context, const QString& text) {
        loguru::Verbosity verbosity = loguru::Verbosity_INFO;
        switch (type) {
            case QtDebugMsg:
                verbosity = 1;
                break;
            case QtWarningMsg:
                verbosity = loguru::Verbosity_WARNING;
                break;
            case QtCriticalMsg:
                verbosity = loguru::Verbosity_ERROR;
                break;
            // Qt performs the abort after its handler returns.
            case QtFatalMsg:
                verbosity = loguru::Verbosity_ERROR;
                break;
            case QtInfoMsg:
                break;
        }
        const QString category = QString::fromUtf8(context.category ? context.category : "default");
        const QString prefix = category == QLatin1String("default") && type != QtFatalMsg
                                   ? QString()
                                   : QStringLiteral("[Qt %1%2] ").arg(category, type == QtFatalMsg ? QStringLiteral(" FATAL") : QString());
        const QByteArray message = (prefix + text).toUtf8();
        loguru::log(verbosity, context.file ? context.file : "Qt", std::max(context.line, 0), "%s", message.constData());
    }
}  // namespace

LogModel::LogModel(int& argc, char** argv, QObject* parent) : QAbstractListModel(parent) {
    loguru::g_flush_interval_ms = 250;
    loguru::add_callback(CallbackId, &LogModel::receive, this, loguru::Verbosity_MAX);
    previous_handler_ = qInstallMessageHandler(qtMessage);
    const QString logDirectory = app_paths::logDirectory();
    const QString file = logDirectory + QLatin1Char('/') + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")) +
                         QStringLiteral("-%1.log").arg(QCoreApplication::applicationPid());
    loguru::init(argc, argv);
    const QByteArray nativeFile = QFile::encodeName(file);
    if (loguru::add_file(nativeFile.constData(), loguru::Truncate, loguru::Verbosity_MAX)) {
        log_file_ = file;
        LOG_F(INFO, "Log file: %s", nativeFile.constData());
    } else {
        LOG_F(WARNING, "Cannot create the application log file.");
    }
    pruneOldLogFiles(logDirectory);
    connect(&timer_, &QTimer::timeout, this, &LogModel::drain);
    timer_.start(100);
#ifdef Q_OS_ANDROID
    QJniEnvironment env;
    if (env.registerNativeMethods("io/github/hhhxiao/bedrockmap/AppLog", {{"onMessage", "(ILjava/lang/String;Ljava/lang/String;)V",
                                                                           reinterpret_cast<void*>(onAndroidLogMessage)}})) {
        QJniObject::callStaticMethod<void>("io/github/hhhxiao/bedrockmap/AppLog", "setNativeEnabled", "(Z)V", jboolean(true));
    }
    env.checkAndClearExceptions();
#endif
}

LogModel::~LogModel() {
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("io/github/hhhxiao/bedrockmap/AppLog", "setNativeEnabled", "(Z)V", jboolean(false));
    QJniEnvironment env;
    env.checkAndClearExceptions();
#endif
    timer_.stop();
    qInstallMessageHandler(previous_handler_);
    loguru::remove_callback(CallbackId);
    if (!log_file_.isEmpty()) {
        const QByteArray path = QFile::encodeName(log_file_);
        loguru::remove_callback(path.constData());
    }
}

QStringList LogModel::historicalLogs() const {
    QStringList labels;
    labels.reserve(historical_files_.size());
    for (const auto& file : historical_files_) labels.append(file.displayTime);
    return labels;
}

QString LogModel::viewFileName() const { return QFileInfo(viewing_history_ ? historical_path_ : log_file_).fileName(); }

QString LogModel::viewHtml() const { return viewing_history_ ? historical_html_ : display_html_; }

void LogModel::refreshHistoricalLogs() {
    historical_files_.clear();

    auto files =
        QDir(app_paths::logDirectory()).entryInfoList(QStringList{QStringLiteral("*.log")}, QDir::Files | QDir::NoSymLinks, QDir::NoSort);
    std::sort(files.begin(), files.end(), [](const QFileInfo& left, const QFileInfo& right) {
        if (left.lastModified() != right.lastModified()) return left.lastModified() > right.lastModified();
        return left.fileName() > right.fileName();
    });

    const QString current_path = QFileInfo(log_file_).absoluteFilePath();
    for (const auto& file : files) {
        if (!current_path.isEmpty() && file.absoluteFilePath() == current_path) continue;
        historical_files_.push_back({file.absoluteFilePath(), file.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))});
    }
    emit historicalLogsChanged();
}

bool LogModel::openHistoricalLog(int index) {
    if (index < 0 || index >= historical_files_.size()) return false;

    const auto& historical_file = historical_files_.at(index);
    QFile file(historical_file.path);
    if (!file.open(QIODevice::ReadOnly)) {
        error_ = tr("Could not read the historical log: %1").arg(file.errorString());
        emit errorChanged();
        return false;
    }
    const QByteArray data = file.read(MaxHistoricalLogBytes + 1);
    if (file.error() != QFileDevice::NoError || data.size() > MaxHistoricalLogBytes) {
        error_ = tr("Could not read the historical log.");
        emit errorChanged();
        return false;
    }

    historical_path_ = historical_file.path;
    QString content = QString::fromUtf8(data);
    content.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    content.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    historical_entries_ = parseHistoricalEntries(content);
    rebuildHistoricalHtml();
    viewing_history_ = true;
    error_.clear();
    emit errorChanged();
    emit viewChanged();
    emit displayChanged();
    return true;
}

void LogModel::showCurrentLog() {
    if (!viewing_history_) return;
    viewing_history_ = false;
    historical_entries_.clear();
    historical_path_.clear();
    historical_html_.clear();
    emit viewChanged();
    emit displayChanged();
}

void LogModel::clearHistoricalLogs() {
    int failed_removals = 0;
    for (const auto& file : historical_files_)
        if (!QFile::remove(file.path)) ++failed_removals;

    historical_entries_.clear();
    historical_path_.clear();
    historical_html_.clear();
    viewing_history_ = false;
    emit viewChanged();
    emit displayChanged();

    error_ = failed_removals > 0 ? tr("Some log files could not be deleted.") : QString{};
    emit errorChanged();
    refreshHistoricalLogs();
}

int LogModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : visible_.size(); }

QVariant LogModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= visible_.size()) return {};
    const auto& entry = visible_.at(index.row());
    if (role == TextRole || role == Qt::DisplayRole) return displayText(entry);
    if (role == SeverityRole) return entry.severity;
    return {};
}

QHash<int, QByteArray> LogModel::roleNames() const { return {{TextRole, "logText"}, {SeverityRole, "severity"}}; }

void LogModel::receive(void* userData, const loguru::Message& message) {
    auto* model = static_cast<LogModel*>(userData);
    const int severity = message.verbosity <= loguru::Verbosity_ERROR     ? 3
                         : message.verbosity == loguru::Verbosity_WARNING ? 2
                         : message.verbosity == loguru::Verbosity_INFO    ? 1
                                                                          : 0;
    const QString prefix = QString::fromUtf8(message.preamble);
    const QString text =
        prefix + QString::fromUtf8(message.indentation) + QString::fromUtf8(message.prefix) + QString::fromUtf8(message.message);
#ifdef Q_OS_ANDROID
    const int priority = severity >= 3   ? ANDROID_LOG_ERROR
                         : severity == 2 ? ANDROID_LOG_WARN
                         : severity == 1 ? ANDROID_LOG_INFO
                                         : ANDROID_LOG_DEBUG;
    __android_log_write(priority, "BedrockMap", text.toUtf8().constData());
#endif
    // Callbacks run on logging threads. Batch delivery so worker bursts never
    // enqueue one GUI event per message or touch the model from those threads.
    QMutexLocker lock(&model->pending_mutex_);
    if (model->pending_.size() == MaxEntries) {
        model->pending_.removeFirst();
        ++model->pending_omitted_;
    }
    model->pending_.append({text.left(32768), prefix.size(), severity});
}

bool LogModel::matches(const Entry& entry) const {
    return entry.severity >= minimum_level_ && (filter_.isEmpty() || entry.text.contains(filter_, Qt::CaseInsensitive));
}

QString LogModel::displayText(const Entry& entry) const { return show_prefix_ ? entry.text : entry.text.mid(entry.prefixLength); }

QList<LogModel::Entry> LogModel::parseHistoricalEntries(const QString& content) {
    static const QRegularExpression prefix(
        QStringLiteral("^\\d{4}-\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2}\\.\\d{3} .*?\\b(INFO|WARNING|ERROR|FATAL|DEBUG|VERBOSE)\\| ?"));

    QList<Entry> entries;
    Entry current;
    bool has_current = false;
    const auto input = content.split(QLatin1Char('\n'), Qt::KeepEmptyParts);
    for (const auto& line : input) {
        const auto match = prefix.match(line);
        if (match.hasMatch()) {
            if (has_current) entries.append(current);
            const QString level = match.captured(1);
            const int severity = level == QStringLiteral("ERROR") || level == QStringLiteral("FATAL") ? 3
                                 : level == QStringLiteral("WARNING")                                 ? 2
                                                                                                      : 1;
            current = {line, match.capturedLength(), severity};
            has_current = true;
        } else {
            if (!has_current) {
                current = {};
                has_current = true;
            } else {
                current.text += QLatin1Char('\n');
            }
            current.text += line;
        }
    }
    if (has_current) entries.append(current);
    return entries;
}

QList<LogModel::Entry> LogModel::filteredEntries(const QList<Entry>& entries) const {
    QList<Entry> filtered;
    filtered.reserve(entries.size());
    for (const auto& entry : entries)
        if (matches(entry)) filtered.append(entry);
    return filtered;
}

QString LogModel::renderEntriesHtml(const QList<Entry>& entries) const {
    QString html;
    for (const auto& entry : entries)
        if (matches(entry)) html += entryHtml(entry);
    return html;
}

void LogModel::rebuildHistoricalHtml() { historical_html_ = renderEntriesHtml(historical_entries_); }

QString LogModel::snapshotEntries(const QList<Entry>& entries, bool complete) const {
    QStringList lines;
    for (const auto& entry : entries) {
        if (!complete && !matches(entry)) continue;
        lines.append(complete ? entry.text : displayText(entry));
    }
    return lines.join(QLatin1Char('\n'));
}

QString LogModel::entryHtml(const Entry& entry) const {
    QString text = displayText(entry).toHtmlEscaped();
    text.replace(QLatin1String("\r\n"), QLatin1String("<br/>"));
    text.replace(QLatin1Char('\r'), QLatin1String("<br/>"));
    text.replace(QLatin1Char('\n'), QLatin1String("<br/>"));
    if (entry.severity >= 3)
        return QStringLiteral("<div style=\"white-space:pre-wrap;\"><span style=\"color:#ed7785;\">%1</span></div>").arg(text);
    if (entry.severity == 2)
        return QStringLiteral("<div style=\"white-space:pre-wrap;\"><span style=\"color:#e6b455;\">%1</span></div>").arg(text);
    return QStringLiteral("<div style=\"white-space:pre-wrap;\">%1</div>").arg(text);
}

void LogModel::rebuildDisplayHtml() {
    display_html_.clear();
    for (const auto& entry : visible_) display_html_ += entryHtml(entry);
}

void LogModel::drain() {
    QList<Entry> batch;
    qulonglong omitted;
    {
        QMutexLocker lock(&pending_mutex_);
        batch.swap(pending_);
        omitted = pending_omitted_;
        pending_omitted_ = 0;
    }
    if (batch.isEmpty() && omitted == 0) return;
    omitted_count_ += omitted;
    const int overflow = std::max(0, int(entries_.size() + batch.size()) - MaxEntries);
    if (overflow > 0) {
        int removedVisible = 0;
        for (int i = 0; i < overflow; ++i)
            if (matches(entries_.at(i))) ++removedVisible;
        if (removedVisible > 0) {
            beginRemoveRows({}, 0, removedVisible - 1);
            visible_.remove(0, removedVisible);
            endRemoveRows();
        }
        entries_.remove(0, overflow);
        omitted_count_ += overflow;
    }
    entries_.append(batch);
    QList<Entry> additions;
    for (const auto& entry : batch)
        if (matches(entry)) additions.append(entry);
    if (!additions.isEmpty()) {
        const int first = visible_.size();
        beginInsertRows({}, first, first + additions.size() - 1);
        visible_.append(additions);
        endInsertRows();
    }
    if (overflow > 0)
        rebuildDisplayHtml();
    else
        for (const auto& entry : additions) display_html_ += entryHtml(entry);
    emit displayChanged();
    emit countChanged();
}

void LogModel::rebuild() {
    beginResetModel();
    visible_ = filteredEntries(entries_);
    rebuildDisplayHtml();
    endResetModel();
    emit displayChanged();
}

void LogModel::setFilter(const QString& text) {
    if (filter_ == text) return;
    filter_ = text;
    if (viewing_history_) rebuildHistoricalHtml();
    rebuild();
    emit filterChanged();
    emit countChanged();
    if (viewing_history_) emit viewChanged();
}

void LogModel::setMinimumLevel(int level) {
    level = std::clamp(level, 0, 3);
    if (minimum_level_ == level) return;
    minimum_level_ = level;
    if (viewing_history_) rebuildHistoricalHtml();
    rebuild();
    emit filterChanged();
    emit countChanged();
    if (viewing_history_) emit viewChanged();
}

void LogModel::setShowPrefix(bool show) {
    if (show_prefix_ == show) return;
    show_prefix_ = show;
    if (viewing_history_) rebuildHistoricalHtml();
    rebuildDisplayHtml();
    if (!visible_.isEmpty()) emit dataChanged(index(0), index(visible_.size() - 1), {TextRole, Qt::DisplayRole});
    emit showPrefixChanged();
    emit displayChanged();
    if (viewing_history_) emit viewChanged();
}

void LogModel::clear() {
    {
        QMutexLocker lock(&pending_mutex_);
        pending_.clear();
        pending_omitted_ = 0;
    }
    entries_.clear();
    omitted_count_ = 0;
    rebuild();
    emit countChanged();
}

QString LogModel::snapshot(bool complete) const { return snapshotEntries(entries_, complete); }

void LogModel::copyText(const QString& text) { QGuiApplication::clipboard()->setText(text); }
void LogModel::copyAll() {
    drain();
    copyText(viewing_history_ ? snapshotEntries(historical_entries_, false) : snapshot());
}

bool LogModel::save(const QUrl& destination) {
    drain();
    error_.clear();
    if ((!destination.isLocalFile() && !platform::isContentUri(destination)) || destination.isEmpty()) {
        error_ = tr("The selected log destination is not supported.");
    } else if (viewing_history_) {
        QFile source(historical_path_);
        const QString writeError = io::DocumentIo::writeStream(destination, [&source](QIODevice& file) {
            if (!source.open(QIODevice::ReadOnly)) return source.errorString();
            while (!source.atEnd()) {
                const QByteArray bytes = source.read(256 * 1024);
                if (source.error() != QFileDevice::NoError) return source.errorString();
                if (file.write(bytes) != bytes.size()) return file.errorString();
            }
            return QString();
        });
        if (!writeError.isEmpty()) error_ = tr("Could not save logs: %1").arg(writeError);
    } else if (destination.isLocalFile() && !log_file_.isEmpty() &&
               io::DocumentIo::canonicalLocalPath(destination.toLocalFile()) == io::DocumentIo::canonicalLocalPath(log_file_)) {
        error_ = tr("Choose a different file from the active log file.");
    } else {
        loguru::flush();
        QFile source(log_file_);
        const QString writeError = io::DocumentIo::writeStream(destination, [this, &source](QIODevice& file) {
            if (!log_file_.isEmpty() && !source.open(QIODevice::ReadOnly)) return source.errorString();
            if (!source.isOpen()) {
                const QByteArray bytes = (snapshot(true) + QLatin1Char('\n')).toUtf8();
                return file.write(bytes) == bytes.size() ? QString() : file.errorString();
            }
            // Freeze the byte count so concurrent logging cannot extend export
            // indefinitely. The full file includes entries evicted from the UI.
            qint64 remaining = source.size();
            while (remaining > 0) {
                const QByteArray bytes = source.read(std::min<qint64>(remaining, 256 * 1024));
                if (bytes.isEmpty()) return source.errorString();
                if (file.write(bytes) != bytes.size()) return file.errorString();
                remaining -= bytes.size();
            }
            return QString();
        });
        if (!writeError.isEmpty()) error_ = tr("Could not save logs: %1").arg(writeError);
    }
    emit errorChanged();
    return error_.isEmpty();
}
