#include <rhi/qrhi.h>

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStyleHints>
#include <memory>

#include "base/appcontext.h"
#include "base/config.h"
#include "base/platform.h"
#include "base/resourcemanager.h"
#include "base/translator.h"
#include "controller/appcontroller.h"
#include "fileopenhandler.h"
#include "loguru/loguru.hpp"
#include "model/logmodel.h"

namespace {
    // Unknown modes let the platform choose the effective color scheme.
    void applyThemeHints(QStyleHints* hints, const QString& colorTheme) {
        if (!hints) return;
        if (colorTheme == QStringLiteral("dark") || colorTheme == QStringLiteral("black")) {
            hints->setColorScheme(Qt::ColorScheme::Dark);
        } else if (colorTheme == QStringLiteral("light")) {
            hints->setColorScheme(Qt::ColorScheme::Light);
        } else {
            hints->setColorScheme(Qt::ColorScheme::Unknown);
        }
    }

    void setupGraphicsBackend() {
        // Qt decides whether to allocate GPU timestamps when creating the scene graph.
        if (setting::current().showMapDebugButton && !qEnvironmentVariableIsSet("QSG_RHI_PROFILE")) qputenv("QSG_RHI_PROFILE", "1");
        QString backend = setting::current().renderBackend;
        const auto environment = qgetenv("QSG_RHI_BACKEND");
        LOG_F(INFO, "Qt Quick render backend: setting=%s QSG_RHI_BACKEND=%s", qPrintable(backend),
              environment.isEmpty() ? "<unset>" : environment.constData());

        // Leave environment overrides to Qt only when no explicit API was requested.
        if (backend == QStringLiteral("automatic") && !environment.isEmpty()) return;
#if defined(Q_OS_ANDROID)
        // Some Android drivers cannot create the Vulkan surface used by QQuickRhiItem.
        if (backend == QStringLiteral("automatic")) backend = QStringLiteral("opengl");
#elif defined(Q_OS_WASM)
        backend = QStringLiteral("opengl");
#endif
        if (backend == QStringLiteral("vulkan")) {
            QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
        } else if (backend == QStringLiteral("opengl")) {
            QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
        } else if (backend == QStringLiteral("d3d11")) {
            QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
        }
    }
}  // namespace

int main(int argc, char* argv[]) {
    platform::installCrashHandler();
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("BedrockMap"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("bedrock-dev.github.io"));
    QCoreApplication::setApplicationName(QString::fromUtf8(constant::SOFTWARE_NAME));
    QCoreApplication::setApplicationVersion(
        QStringLiteral("%1+%2").arg(constant::softwareVersion().toString().mid(1), QString::fromUtf8(GIT_COMMIT_HASH)));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/bedrockmap/icons/app.svg")));
    FileOpenHandler fileOpenHandler(app);
    // Keep logging alive until all models, sessions and the QML engine exit.
    auto logs = std::make_unique<LogModel>(argc, argv);
    LOG_F(INFO, "BedrockMap %s | commit %s | Qt %s | Controls style %s", BEDROCKMAP_VERSION, GIT_COMMIT_HASH, qVersion(),
          qgetenv("QT_QUICK_CONTROLS_STYLE").constData());
#ifdef Q_OS_ANDROID
    const QByteArray androidDeviceInfo = platform::androidDeviceInfo().toUtf8();
    if (!androidDeviceInfo.isEmpty()) LOG_F(INFO, "Android device: %s", androidDeviceInfo.constData());
#endif
    setting::init();
    setupGraphicsBackend();
    constant::initColorTable();
    AppContext appContext;
    appContext.initialize(app);

    // Create application services after settings and language resolution.
    // Transfer the early log model so AppController owns its full lifecycle.
    AppController appController(std::move(logs), appContext);
    QObject::connect(&fileOpenHandler, &FileOpenHandler::fileOpenRequested, &appController, &AppController::openFile);
    auto& settingsModel = *appController.settings();
    // Let Qt's platform palette follow the same explicit/system theme mode that
    // the QML Theme object uses.
    applyThemeHints(app.styleHints(), settingsModel.colorTheme());
    QObject::connect(&settingsModel, &SettingsViewModel::colorThemeChanged, &app,
                     [&app, &settingsModel] { applyThemeHints(app.styleHints(), settingsModel.colorTheme()); });
    QObject::connect(&settingsModel, &SettingsViewModel::fontSizeChanged, &app,
                     [&appContext, &settingsModel] { appContext.fonts().applySize(settingsModel.fontSize()); });

    // The QML engine owns the window and every page instance, so it must be
    // destroyed before the models and controllers its bindings reference.
    QQmlApplicationEngine engine;
    QVariantMap windowProperties;
#ifdef BEDROCKMAP_DEVELOPMENT_TAG
    windowProperties.insert(QStringLiteral("buildTag"), QStringLiteral(BEDROCKMAP_DEVELOPMENT_TAG));
#endif
#ifdef BEDROCKMAP_DEVELOPMENT_BUILD
    windowProperties.insert(QStringLiteral("developmentBuild"), true);
#endif
    engine.setInitialProperties(windowProperties);
    // CMake also copies Qt modules next to the executable for local runs.
    engine.addImportPath(QCoreApplication::applicationDirPath() + QStringLiteral("/qml"));

    QObject::connect(&settingsModel, &SettingsViewModel::languageChanged, &engine, [&app, &engine, &settingsModel, &appContext] {
        const QString configured = settingsModel.language();
        const QString language =
            configured.isEmpty() || configured == QStringLiteral("system") ? appContext.translator().systemLanguage() : configured;
        appContext.translator().setupTranslation(app, language);
        engine.retranslate();
    });
    engine.loadFromModule("BedrockMap", "Main");
    if (engine.rootObjects().isEmpty()) return 1;
    if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
        QObject::connect(
            window, &QQuickWindow::beforeRendering, window,
            [window] {
                if (auto* rhi = window->rhi()) {
                    LOG_F(INFO, "Qt Quick render backend: actual=%s device=%s", rhi->backendName(),
                          rhi->driverInfo().deviceName.constData());
                } else {
                    LOG_F(WARNING, "Qt Quick render backend: no RHI, graphicsApi=%d", int(window->rendererInterface()->graphicsApi()));
                }
            },
            Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
#ifdef Q_OS_ANDROID
        // Keep the native startup cover until Qt has submitted its first frame.
        QObject::connect(
            window, &QQuickWindow::frameSwapped, window, [] { QNativeInterface::QAndroidApplication::hideSplashScreen(); },
            Qt::SingleShotConnection);
#endif
    }
    fileOpenHandler.start();

    // Development hook: open a world straight away so the map can be inspected
    // (or driven by a script) without walking the world list first.
    const QString startupWorld = qEnvironmentVariable("BEDROCKMAP_OPEN_WORLD");
    if (!startupWorld.isEmpty()) appController.openWorld(startupWorld, QString());
    // Development hook: land on a specific app page (0 worlds, 1 open worlds,
    // 2 tools, 3 settings) for inspection.
    const QString startupPage = qEnvironmentVariable("BEDROCKMAP_START_PAGE");
    if (!startupPage.isEmpty()) appController.setCurrentPage(startupPage.toInt());

    return app.exec();
}
