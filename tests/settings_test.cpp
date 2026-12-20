/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "settings.h"
#include <QCoreApplication>
#include <QFile>
#include <QSettings>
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

    // Test-scoped QSettings so the real app configuration is untouched.
    const QString org = QStringLiteral("sahkonseuranta-test");
    const QString appl = QStringLiteral("settings-test");
    QFile::remove(Settings::settingsFilePath(org, appl));

    Settings s(nullptr, org, appl);
    check(s.cheapThreshold() == 5.0, "default cheap threshold is 5.0");
    check(s.expensiveThreshold() == 10.0, "default expensive threshold is 10.0");
    check(s.resolution() == 15, "default resolution is 15 min");
    check(s.widgetEnabled() == false, "default widgetEnabled is false (default off, issue #46)");
    check(s.notificationsEnabled() == false, "default notificationsEnabled is false (default off, issue #51)");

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

    s.setWidgetEnabled(true);
    check(s.widgetEnabled() == true, "widgetEnabled set to true");
    s.setWidgetEnabled(true);
    check(s.widgetEnabled() == true, "setting widgetEnabled true again is a no-op");
    s.setWidgetEnabled(false);
    check(s.widgetEnabled() == false, "widgetEnabled set back to false");

    s.setNotificationsEnabled(true);
    check(s.notificationsEnabled() == true, "notificationsEnabled set to true");
    s.setNotificationsEnabled(true);
    check(s.notificationsEnabled() == true, "setting notificationsEnabled true again is a no-op");
    s.setNotificationsEnabled(false);
    check(s.notificationsEnabled() == false, "notificationsEnabled set back to false");

    s.setWidgetEnabled(true);
    s.setNotificationsEnabled(true);

    // Issue #47 regression: every save() must flush to disk synchronously
    // (sync()), not only when the QSettings object is destroyed — otherwise
    // a killed app / reboot loses all settings. Assert all five keys on disk.
    QFile f(Settings::settingsFilePath(org, appl));
    check(f.open(QIODevice::ReadOnly), "settings file exists on disk right after save (#47)");
    const QByteArray ini = f.readAll();
    f.close();
    check(ini.contains("cheapThreshold=0"), "cheap threshold on disk after save (#47)");
    check(ini.contains("expensiveThreshold=8"), "expensive threshold on disk after save (#47)");
    check(ini.contains("resolution=60"), "resolution on disk after save (#47)");
    check(ini.contains("widgetEnabled=true"), "widgetEnabled on disk after save (#46+#47)");
    check(ini.contains("notificationsEnabled=true"), "notificationsEnabled on disk after save (#51+#47)");

    // A fresh instance must read back the persisted values.
    Settings s2(nullptr, org, appl);
    check(s2.cheapThreshold() == 0.0, "cheap threshold persisted");
    check(s2.expensiveThreshold() == 8.0, "expensive threshold persisted");
    check(s2.resolution() == 60, "resolution persisted");
    check(s2.widgetEnabled() == true, "widgetEnabled persisted");
    check(s2.notificationsEnabled() == true, "notificationsEnabled persisted");

    QFile::remove(Settings::settingsFilePath(org, appl));

    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
