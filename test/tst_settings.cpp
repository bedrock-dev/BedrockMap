// Settings persistence and validation.

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include "base/config.h"
#include "controller/settingsviewmodel.h"
#include "support/testsupport.h"

class TstSettings : public QObject {
    Q_OBJECT

   private slots:
    void init() {
        testsupport::clearAppData();
        setting::load();
    }

    void saveLoad_roundTrip() {
        SettingsViewModel edited(nullptr);
        edited.setColorTheme(QStringLiteral("dark"));
        edited.setThreadCount(7);
        edited.setMaxGlobalDataLoadCount(123);
        edited.setLoadGlobalData(false);
        QVERIFY(edited.save());

        setting::load();
        SettingsViewModel reloaded(nullptr);
        QCOMPARE(reloaded.colorTheme(), QStringLiteral("dark"));
        QCOMPARE(reloaded.threadCount(), 7);
        QCOMPARE(reloaded.maxGlobalDataLoadCount(), 123);
        QCOMPARE(reloaded.loadGlobalData(), false);
    }

    void reset_defaults() {
        SettingsViewModel settings(nullptr);
        settings.setColorTheme(QStringLiteral("black"));
        settings.setThreadCount(9);
        settings.reset();

        const setting::Settings defaults;
        QCOMPARE(settings.colorTheme(), defaults.colorTheme);
        QCOMPARE(settings.threadCount(), defaults.threadCount);
        QCOMPARE(settings.fontSize(), defaults.fontSize > 0 ? defaults.fontSize : settings.defaultFontSize());
    }

    void customWorldPaths() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString first = directory.filePath(QStringLiteral("first"));
        const QString second = directory.filePath(QStringLiteral("second"));
        QVERIFY(QDir().mkpath(first));
        QVERIFY(QDir().mkpath(second));

        SettingsViewModel settings(nullptr);
        QVERIFY(settings.addCustomWorldPath(first).isEmpty());
        QVERIFY(settings.addCustomWorldPath(first).isEmpty());
        QVERIFY(settings.addCustomWorldPath(second).isEmpty());

        setting::load();
        SettingsViewModel reloaded(nullptr);
        QCOMPARE(reloaded.addCustomWorldPath(first), QString());
        QCOMPARE(setting::current().customWorldPaths.size(), 2);

        QVERIFY(settings.removeCustomWorldPath(first).isEmpty());
        setting::load();
        QCOMPARE(setting::current().customWorldPaths, QStringList{second});
        QVERIFY(!settings.addCustomWorldPath(QStringLiteral("relative/path")).isEmpty());
    }

    void invalidValues_clamped() {
        SettingsViewModel settings(nullptr);
        settings.setThreadCount(0);
        settings.setLeveldbXorMode(99);
        settings.setFontSize(999);
        settings.setActorBorderWidth(-5);
        settings.setMaxGlobalDataLoadCount(-1);

        QCOMPARE(settings.threadCount(), 1);
        QCOMPARE(settings.leveldbXorMode(), 2);
        QCOMPARE(settings.fontSize(), 96);
        QCOMPARE(settings.actorBorderWidth(), 0);
        QCOMPARE(settings.maxGlobalDataLoadCount(), 0);
    }
};

QTEST_MAIN(TstSettings)
#include "tst_settings.moc"
