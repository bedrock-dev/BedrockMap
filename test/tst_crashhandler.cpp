// Crash handler (P1): platform::installCrashHandler on Windows.
// Test items are listed in test/README.md.

#include <QProcess>
#include <QRegularExpression>
#include <QtTest>

#include "support/testsupport.h"

class TstCrashHandler : public QObject {
    Q_OBJECT

   private slots:
    void accessViolation_report() {
#if !defined(Q_OS_WIN) || !defined(BEDROCKMAP_ENABLE_CRASH_HANDLER)
        QSKIP("The native crash handler is only built for Windows MinGW.");
#else
        QProcess helper;
        helper.start(QStringLiteral(BEDROCKMAP_CRASH_HELPER), QStringList{});
        QVERIFY(helper.waitForFinished(30000));
        const QString report = QString::fromLocal8Bit(helper.readAllStandardError());

        QCOMPARE(helper.exitStatus(), QProcess::CrashExit);
        QVERIFY2(report.contains(QStringLiteral("ACCESS_VIOLATION")), qPrintable(report));
        QVERIFY2(report.contains(QStringLiteral("write of address 0x0")), qPrintable(report));
        // Every frame carries module+offset for offline symbolization.
        const QRegularExpression first_frame(QStringLiteral(R"(#0 crash_helper\.exe\+0x[0-9a-f]+)"));
        QVERIFY2(first_frame.match(report).hasMatch(), qPrintable(report));
        // libbacktrace resolves the faulting function and its caller in order.
        const auto fault = report.indexOf(QStringLiteral("bedrockmapCrashHelperFault"));
        const auto caller = report.indexOf(QStringLiteral("bedrockmapCrashHelperCaller"));
        QVERIFY2(fault >= 0 && caller > fault, qPrintable(report));
        const QRegularExpression source_line(QStringLiteral(R"(at [^\r\n]*crash_helper\.cpp:[1-9][0-9]*\b)"));
        QVERIFY2(source_line.match(report.sliced(fault, caller - fault)).hasMatch(), qPrintable(report));
#endif
    }

    void install_noCrash() {
#if !defined(Q_OS_WIN) || !defined(BEDROCKMAP_ENABLE_CRASH_HANDLER)
        QSKIP("The native crash handler is only built for Windows MinGW.");
#else
        QProcess helper;
        helper.start(QStringLiteral(BEDROCKMAP_CRASH_HELPER), QStringList{QStringLiteral("--no-crash")});
        QVERIFY(helper.waitForFinished(30000));
        QCOMPARE(helper.exitStatus(), QProcess::NormalExit);
        QCOMPARE(helper.exitCode(), 0);
        // Installing the handler preloads symbols; that must not print errors.
        QVERIFY(!helper.readAllStandardError().contains("[backtrace]"));
#endif
    }
};

QTEST_MAIN(TstCrashHandler)
#include "tst_crashhandler.moc"
