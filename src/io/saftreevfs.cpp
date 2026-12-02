#include <QtGlobal>

#if defined(Q_OS_ANDROID)

#include <QCoreApplication>
#include <QFileInfo>
#include <QJniEnvironment>
#include <QJniObject>
#include <QUrlQuery>
#include <algorithm>

#include "base/platform.h"
#include "io/androidcontentio.h"
#include "io/vfs.h"

namespace io {
    namespace {
        constexpr auto relativePathQuery = "__bedrockmap_relative_path";
        /// Set on URLs returned by entries(); lets Java skip the path walk.
        constexpr auto documentIdQuery = "__bedrockmap_document_id";
        constexpr auto treeSignature =
            "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;";

        struct TreeLocation {
            QUrl root;
            QString relative;
            QString documentId;
        };

        TreeLocation treeLocation(const QUrl& url) {
            QUrlQuery query(url);
            const QString relative = query.queryItemValue(QString::fromLatin1(relativePathQuery), QUrl::FullyDecoded);
            const QString documentId = query.queryItemValue(QString::fromLatin1(documentIdQuery), QUrl::FullyDecoded);
            query.removeAllQueryItems(QString::fromLatin1(relativePathQuery));
            query.removeAllQueryItems(QString::fromLatin1(documentIdQuery));
            QUrl root = url;
            root.setQuery(query);
            return {root, relative, documentId};
        }

        QUrl childUrl(const TreeLocation& parent, const QString& name, const QString& documentId) {
            const QString relative = parent.relative.isEmpty() ? name : parent.relative + QLatin1Char('/') + name;
            QUrl url = parent.root;
            QUrlQuery query(url);
            // Encode the values: '&', '=' and '+' are query delimiters.
            query.addQueryItem(QString::fromLatin1(relativePathQuery), QString::fromLatin1(QUrl::toPercentEncoding(relative)));
            query.addQueryItem(QString::fromLatin1(documentIdQuery), QString::fromLatin1(QUrl::toPercentEncoding(documentId)));
            url.setQuery(query);
            return url;
        }

        QString jniString(const QJniObject& object) { return object.isValid() ? object.toString() : QString{}; }

        QString callTree(const char* method, const TreeLocation& location) {
            const auto context = QNativeInterface::QAndroidApplication::context();
            if (!context.isValid()) return QCoreApplication::translate("Vfs", "The Android activity is unavailable.");
            const auto tree = QJniObject::fromString(location.root.toString(QUrl::FullyEncoded));
            const auto path = QJniObject::fromString(location.relative);
            const auto id = QJniObject::fromString(location.documentId);
            const auto result =
                QJniObject::callStaticObjectMethod("io/github/hhhxiao/bedrockmap/SafTreeIo", method, treeSignature, context.object(),
                                                   tree.object<jstring>(), path.object<jstring>(), id.object<jstring>());
            QJniEnvironment env;
            if (env.checkAndClearExceptions() || !result.isValid())
                return QCoreApplication::translate("Vfs", "Cannot access the selected Android folder.");
            return jniString(result);
        }
    }  // namespace

    bool SafTreeVfsBackend::supports(const QUrl& url) const {
        const auto location = treeLocation(url);
        if (!platform::isContentUri(location.root)) return false;
        const auto context = QNativeInterface::QAndroidApplication::context();
        if (!context.isValid()) return false;
        const auto source = QJniObject::fromString(location.root.toString(QUrl::FullyEncoded));
        const jboolean isTree = QJniObject::callStaticMethod<jboolean>("io/github/hhhxiao/bedrockmap/DocumentMetadata", "isTreeUri",
                                                                       "(Landroid/content/Context;Ljava/lang/String;)Z", context.object(),
                                                                       source.object<jstring>());
        QJniEnvironment env;
        return !env.checkAndClearExceptions() && isTree;
    }

    OpenReadResult SafTreeVfsBackend::openRead(const QUrl& url) const {
        const auto location = treeLocation(url);
        if (location.relative.isEmpty())
            return {{}, QCoreApplication::translate("Vfs", "The selected tree is a directory, not a document.")};
        const QString document = callTree("documentUri", location);
        if (document.isEmpty() || document.startsWith(QStringLiteral("ERR:")) || document.startsWith(QStringLiteral("MISSING")))
            return {{}, QCoreApplication::translate("Vfs", "The selected document is unavailable.")};
        return ContentDocumentVfsBackend{}.openRead(QUrl(document));
    }

    QString SafTreeVfsBackend::writeStream(const QUrl& url, const StreamWriter& writer, const WriteOptions& options) const {
        Q_UNUSED(url);
        Q_UNUSED(writer);
        Q_UNUSED(options);
        return QCoreApplication::translate("Vfs", "SAF directories are read-only.");
    }

    QString SafTreeVfsBackend::displayName(const QUrl& url) const {
        const auto location = treeLocation(url);
        if (!location.relative.isEmpty()) return QFileInfo(location.relative).fileName();
        return detail::contentDisplayName(location.root);
    }

    QString SafTreeVfsBackend::resolveNativeDirectory(const QUrl& source) const { return detail::resolveContentTreePath(source); }

    StatResult SafTreeVfsBackend::stat(const QUrl& url) const {
        const auto location = treeLocation(url);
        const QString result = callTree("statTree", location);
        if (result == QStringLiteral("MISSING")) return {};
        if (result.startsWith(QStringLiteral("ERR:"))) return {{}, result.mid(4)};
        if (!result.startsWith(QStringLiteral("OK:"))) return {{}, QCoreApplication::translate("Vfs", "Invalid tree metadata.")};
        const QStringList fields = result.mid(3).split(QChar::Null);
        if (fields.size() != 3) return {{}, QCoreApplication::translate("Vfs", "Invalid tree metadata.")};
        FileInfo info;
        info.exists = true;
        info.isDirectory = fields[0] == QStringLiteral("1");
        info.isFile = !info.isDirectory;
        info.size = fields[1].toULongLong();
        info.modified = fields[2].toLongLong();
        return {info, {}};
    }

    ListResult SafTreeVfsBackend::list(const QUrl& url) const {
        const auto location = treeLocation(url);
        const QString result = callTree("listTree", location);
        if (result.startsWith(QStringLiteral("ERR:"))) return {{}, result.mid(4)};
        if (!result.startsWith(QStringLiteral("OK:"))) return {{}, QCoreApplication::translate("Vfs", "Invalid directory listing.")};
        QStringList names = result.mid(3).split(QChar::Null, Qt::SkipEmptyParts);
        names.sort();
        return {names, {}};
    }

    EntriesResult SafTreeVfsBackend::entries(const QUrl& directory) const {
        const auto location = treeLocation(directory);
        const QString result = callTree("entriesTree", location);
        if (result.startsWith(QStringLiteral("ERR:"))) return {{}, result.mid(4)};
        if (!result.startsWith(QStringLiteral("OK:"))) return {{}, QCoreApplication::translate("Vfs", "Invalid directory listing.")};
        const QString body = result.mid(3);
        if (body.isEmpty()) return {};
        // Records of {document ID, name, is directory, size, modified seconds}.
        constexpr qsizetype width = 5;
        const QStringList fields = body.split(QChar::Null);
        if (fields.size() % width != 0) return {{}, QCoreApplication::translate("Vfs", "Invalid directory listing.")};
        EntriesResult listed;
        listed.entries.reserve(static_cast<size_t>(fields.size() / width));
        for (qsizetype index = 0; index < fields.size(); index += width) {
            DirectoryEntry entry;
            entry.name = fields[index + 1];
            entry.url = childUrl(location, entry.name, fields[index]);
            entry.info.exists = true;
            entry.info.isDirectory = fields[index + 2] == QStringLiteral("1");
            entry.info.isFile = !entry.info.isDirectory;
            entry.info.size = fields[index + 3].toULongLong();
            entry.info.modified = fields[index + 4].toLongLong();
            listed.entries.push_back(std::move(entry));
        }
        std::sort(listed.entries.begin(), listed.entries.end(),
                  [](const DirectoryEntry& a, const DirectoryEntry& b) { return a.name < b.name; });
        return listed;
    }

}  // namespace io

#endif
