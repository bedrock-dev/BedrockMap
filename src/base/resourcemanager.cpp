#include "base/resourcemanager.h"

#include <QColor>
#include <QDirIterator>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QStringList>
#ifdef Q_OS_WASM
#include <emscripten.h>
#endif

#include "base/config.h"
#include "loguru/loguru.hpp"

namespace {
    void setUiFont(const QString& family) {
        QFont font = QGuiApplication::font();
        if (!family.isEmpty()) font.setFamily(family);
        const QStringList fallback{font.family()};
        if (!font.family().isEmpty()) {
            for (const auto script : {QChar::Script_Han, QChar::Script_Common}) {
                if (QFontDatabase::applicationFallbackFontFamilies(script) != fallback)
                    QFontDatabase::setApplicationFallbackFontFamilies(script, fallback);
            }
        }
        QGuiApplication::setFont(font);
    }

#if defined(Q_OS_ANDROID) || defined(Q_OS_WASM)
    QString loadUiFamily(const QString& path) {
        const int id = QFontDatabase::addApplicationFont(path);
        if (id == -1) LOG_F(ERROR, "Can not load UI font %s", path.toUtf8().constData());
        const QStringList families = QFontDatabase::applicationFontFamilies(id);
        if (families.isEmpty()) return {};
        LOG_F(INFO, "UI font: %s", families.first().toUtf8().constData());
        return families.first();
    }
#endif

#ifdef Q_OS_WASM
    const QString localFontPath = QStringLiteral("/bedrockmap-local-font.ttf");
#endif

    QImage addBorder(const QImage& image, int border_width) {
        QImage result(image.width() + border_width * 2, image.height() + border_width * 2, QImage::Format_RGBA8888);
        result.fill(Qt::transparent);
        for (int x = 0; x < result.width(); ++x) {
            for (int y = 0; y < result.height(); ++y) {
                const int source_x = x - border_width;
                const int source_y = y - border_width;
                if (source_x >= 0 && source_x < image.width() && source_y >= 0 && source_y < image.height() &&
                    image.pixelColor(source_x, source_y).alpha() != 0) {
                    result.setPixelColor(x, y, image.pixelColor(source_x, source_y));
                    continue;
                }
                for (int dx = -border_width; dx <= border_width; ++dx) {
                    for (int dy = -border_width; dy <= border_width; ++dy) {
                        const int neighbor_x = source_x + dx;
                        const int neighbor_y = source_y + dy;
                        if (neighbor_x >= 0 && neighbor_x < image.width() && neighbor_y >= 0 && neighbor_y < image.height() &&
                            image.pixelColor(neighbor_x, neighbor_y).alpha() != 0) {
                            result.setPixelColor(x, y, QColor(setting::current().actorBorderColor));
                            dx = border_width;
                            break;
                        }
                    }
                }
            }
        }
        return result;
    }
}  // namespace

#ifdef Q_OS_WASM
extern "C" EMSCRIPTEN_KEEPALIVE int bedrockmapApplyLocalFont() {
    if (!QGuiApplication::instance()) return 0;
    const QString family = loadUiFamily(localFontPath);
    if (family.isEmpty()) return 0;
    setUiFont(family);
    return 1;
}
#endif

void ResourceManager::initialize() {
    if (fallback_image_) return;

    QDirIterator it(QStringLiteral(":/bedrockmap/icons/entity"), QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QImage image(it.next());
        const QString key = it.fileName().replace(QStringLiteral(".png"), QString());
        actor_images_.insert_or_assign(key, std::make_unique<QImage>(addBorder(image, setting::current().actorBorderWidth)));
    }
    for (const auto& key : {QStringLiteral("player"), QStringLiteral("portal")}) {
        const QImage image(QStringLiteral(":/bedrockmap/icons/others/%1.png").arg(key));
        if (!image.isNull())
            actor_images_.insert_or_assign(key, std::make_unique<QImage>(addBorder(image, setting::current().actorBorderWidth)));
    }
    fallback_image_ = std::make_unique<QImage>(QStringLiteral(":/bedrockmap/icons/what.png"));
}

const QImage* ResourceManager::actorImage(const QString& key) const {
    const auto it = actor_images_.find(key);
    return it == actor_images_.end() ? fallback_image_.get() : it->second.get();
}

std::vector<const QImage*> ResourceManager::markerIcons() const {
    std::vector<const QImage*> result;
    result.reserve(static_cast<std::size_t>(actor_images_.size()) + 1);
    for (const auto& [key, image] : actor_images_) {
        Q_UNUSED(key);
        result.push_back(image.get());
    }
    if (fallback_image_) result.push_back(fallback_image_.get());
    return result;
}

void FontManager::initialize(const setting::Settings& settings) {
    if (initialized_) return;

#if defined(Q_OS_ANDROID) || defined(Q_OS_WASM)
    static const QString uiFamily = [] {
#ifdef Q_OS_WASM
        return QFileInfo::exists(localFontPath) ? loadUiFamily(localFontPath) : QString{};
#else
        return loadUiFamily(QString::fromLatin1(constant::ANDROID_UI_FONT_REGULAR_RESOURCE));
#endif
    }();
#endif

    static const int monospaceFontId = QFontDatabase::addApplicationFont(QString::fromLatin1(constant::MONOSPACE_FONT_RESOURCE));
    if (monospaceFontId == -1) LOG_F(WARNING, "Can not load font %s", constant::MONOSPACE_FONT_RESOURCE);

#if defined(Q_OS_ANDROID) || defined(Q_OS_WASM)
    setUiFont(uiFamily);
#else
    setUiFont({});
#endif
    initialized_ = true;
    applySize(settings.fontSize);
}

void FontManager::applySize(int point_size) {
    QFont font = QGuiApplication::font();
    font.setPointSize(point_size > 0 ? point_size : constant::DEFAULT_FONT_POINT_SIZE);
    QGuiApplication::setFont(font);
}
