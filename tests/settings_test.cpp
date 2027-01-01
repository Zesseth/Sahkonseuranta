/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "settings.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

namespace {
int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char *what)
{
    ++g_checks;
    if (!ok) {
        ++g_failures;
        printf("FAIL: %s\n", what);
    } else {
        printf("ok  : %s\n", what);
    }
}
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QTemporaryDir config;
    if (!config.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(config.path()));
    const QString org = QFileInfo(config.path()).fileName();
    const QString appl = QStringLiteral("settings-test");

    Settings s(nullptr, org, appl);
    check(s.cheapThreshold() == 5.0, "default cheap threshold is 5.0");
    check(s.expensiveThreshold() == 10.0, "default expensive threshold is 10.0");
    check(s.resolution() == 15, "default resolution is 15 min");
    check(s.notificationsEnabled() == false, "default notificationsEnabled is false (default off, issue #51)");
    check(s.backgroundMinutes() == 0, "background refresh is off by default");

    s.setCheapThreshold(4.5);
    check(s.cheapThreshold() == 5.0, "cheap threshold rounds to whole cents");
    check(s.expensiveThreshold() == 10.0, "expensive threshold unchanged");

    s.setExpensiveThreshold(1.0);
    check(s.expensiveThreshold() == 6.0, "expensive threshold clamped to cheap + 1");

    s.setExpensiveThreshold(5.0);
    check(s.expensiveThreshold() == 6.0, "expensive threshold cannot equal cheap");

    s.setCheapThreshold(7.0);
    check(s.cheapThreshold() == 7.0, "cheap threshold set to 7");
    check(s.expensiveThreshold() == 8.0, "raising cheap pushes expensive to cheap + 1");

    s.setCheapThreshold(-1.0);
    check(s.cheapThreshold() == 0.0, "negative cheap threshold clamps to 0");
    check(s.expensiveThreshold() == 8.0, "lowering cheap leaves expensive unchanged");

    s.setResolution(30);
    check(s.resolution() == 15, "invalid resolution 30 rejected");
    s.setResolution(60);
    check(s.resolution() == 60, "resolution 60 accepted");
    s.setResolution(0);
    check(s.resolution() == 60, "invalid resolution 0 rejected");

    s.setBackgroundMinutes(5);
    check(s.backgroundMinutes() == 0, "removed background interval 5 rejected");
    s.setBackgroundMinutes(30);
    check(s.backgroundMinutes() == 30, "background interval 30 accepted");
    s.setBackgroundMinutes(15);
    check(s.backgroundMinutes() == 15, "background interval 15 accepted");
    s.setBackgroundMinutes(60);
    check(s.backgroundMinutes() == 60, "background interval 60 accepted");
    s.setBackgroundMinutes(7);
    check(s.backgroundMinutes() == 60, "invalid background interval 7 leaves the value unchanged");
    s.setBackgroundMinutes(0);
    check(s.backgroundMinutes() == 0, "background refresh can be switched off again");
    s.setBackgroundMinutes(15);

    s.setNotificationsEnabled(true);
    check(s.notificationsEnabled() == true, "notificationsEnabled set to true");
    s.setNotificationsEnabled(true);
    check(s.notificationsEnabled() == true, "setting notificationsEnabled true again is a no-op");
    s.setNotificationsEnabled(false);
    check(s.notificationsEnabled() == false, "notificationsEnabled set back to false");

    s.setNotificationsEnabled(true);

    // Issue #47 regression: every save() must flush to disk synchronously
    // (sync()), not only when the QSettings object is destroyed — otherwise
    // a killed app / reboot loses all settings. Assert all keys on disk.
    QFile f(Settings::settingsFilePath(org, appl));
    check(f.open(QIODevice::ReadOnly), "settings file exists on disk right after save (#47)");
    const QByteArray ini = f.readAll();
    f.close();
    check(ini.contains("cheapThreshold=0"), "cheap threshold on disk after save (#47)");
    check(ini.contains("expensiveThreshold=8"), "expensive threshold on disk after save (#47)");
    check(ini.contains("resolution=60"), "resolution on disk after save (#47)");
    check(ini.contains("notificationsEnabled=true"), "notificationsEnabled on disk after save (#51+#47)");

    check(ini.contains("backgroundMinutes=15"), "background interval on disk after save");

    // A fresh instance must read back the persisted values.
    Settings s2(nullptr, org, appl);
    check(s2.cheapThreshold() == 0.0, "cheap threshold persisted");
    check(s2.expensiveThreshold() == 8.0, "expensive threshold persisted");
    check(s2.resolution() == 60, "resolution persisted");
    check(s2.notificationsEnabled() == true, "notificationsEnabled persisted");
    check(s2.backgroundMinutes() == 15, "background interval persisted");


    {
        QSettings oldConfig(Settings::settingsFilePath(org, appl), QSettings::IniFormat);
        oldConfig.setValue("backgroundMinutes", 5);
        oldConfig.sync();
    }
    Settings oldSettings(nullptr, org, appl);
    check(oldSettings.backgroundMinutes() == 0, "old 5 minute setting loads as off");

    QFile::remove(Settings::settingsFilePath(org, appl));
    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
