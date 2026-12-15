/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "pricefetcher.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QNetworkProxy>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#ifdef Q_OS_LINUX
#include <QList>
#include <dirent.h>
#include <time.h>
#include <unistd.h>
#endif

namespace {
#ifdef Q_OS_LINUX
struct TimerFd {
    int clockId = -1;
    long long remainingSeconds = -1;
};

// All timerfds this process holds, with the clock and the time left
// until expiry as reported by /proc/self/fdinfo
QList<TimerFd> timerFds()
{
    QList<TimerFd> result;
    DIR *dir = opendir("/proc/self/fd");
    if (!dir)
        return result;
    while (dirent *entry = readdir(dir)) {
        char path[64];
        char link[64];
        snprintf(path, sizeof(path), "/proc/self/fd/%s", entry->d_name);
        const ssize_t len = readlink(path, link, sizeof(link) - 1);
        if (len <= 0)
            continue;
        if (QString::fromLatin1(link, static_cast<int>(len)) != QLatin1String("anon_inode:[timerfd]"))
            continue;
        snprintf(path, sizeof(path), "/proc/self/fdinfo/%s", entry->d_name);
        FILE *info = fopen(path, "r");
        if (!info)
            continue;
        TimerFd fd;
        char line[128];
        while (fgets(line, sizeof(line), info)) {
            int clockId;
            long long sec;
            long long nsec;
            if (sscanf(line, "clockid: %d", &clockId) == 1)
                fd.clockId = clockId;
            else if (sscanf(line, "it_value: (%lld, %lld)", &sec, &nsec) == 2)
                fd.remainingSeconds = sec;
        }
        fclose(info);
        result.append(fd);
    }
    closedir(dir);
    return result;
}
#endif

// Is the fetcher's background refresh armed to fire in about `seconds`?
// On Linux it is a CLOCK_BOOTTIME timerfd, which keeps counting while the
// device is suspended (a QTimer does not) but never wakes it; the clock
// and the time left are read from /proc. Elsewhere the fetcher falls back
// to the ordinary refresh timer.
bool backgroundArmed(QTimer *refreshTimer, int seconds)
{
#ifdef Q_OS_LINUX
    const QList<TimerFd> fds = timerFds();
    return fds.size() == 1 && !refreshTimer->isActive() && fds.first().clockId == CLOCK_BOOTTIME
            && fds.first().remainingSeconds > seconds - 10 && fds.first().remainingSeconds <= seconds;
#else
    return refreshTimer->isActive() && refreshTimer->interval() == seconds * 1000;
#endif
}
}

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

    {
        // A fetch that fails in the background gets one early retry; a
        // second failure waits for the normal interval. The refused proxy
        // makes every request fail at once.
        QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, "127.0.0.1", 1));
        PriceFetcher g;
        QTimer *gTimer = g.findChild<QTimer *>(QString(), Qt::FindDirectChildrenOnly);
        g.setBackgroundMinutes(30);
        g.setApplicationActive(false);
        auto failOnce = [&]() {
            QEventLoop loop;
            QObject::connect(&g, &PriceFetcher::loadingChanged, &loop, [&]() {
                if (!g.loading())
                    loop.quit();
            });
            QTimer::singleShot(10000, &loop, &QEventLoop::quit);
            g.refresh();
            loop.exec();
        };
        failOnce();
        check(!g.errorString().isEmpty(), "background fetch fails with the refused proxy");
        check(gTimer && backgroundArmed(gTimer, 60), "first background failure arms a one minute retry");
        failOnce();
        check(gTimer && backgroundArmed(gTimer, 30 * 60), "second background failure waits for the interval");
        QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::DefaultProxy));
    }

    PriceFetcher f;
    QTimer *refreshTimer = f.findChild<QTimer *>(QString(), Qt::FindDirectChildrenOnly);
    if (!refreshTimer) {
        check(false, "fetcher owns a refresh timer");
        return 1;
    }
    check(refreshTimer->isActive(), "foreground refresh timer starts");
    auto armed = [&](int minutes) { return backgroundArmed(refreshTimer, minutes * 60); };
    check(!armed(30), "no background refresh while the app is active");
    f.setBackgroundMinutes(30);
    check(refreshTimer->interval() < 30 * 60 * 1000, "background setting leaves foreground cadence alone");
    check(!armed(30), "setting alone does not arm the timer while active");
    f.setApplicationActive(false);
    check(armed(30), "going to the background arms the selected interval");
    f.setApplicationActive(false);
    check(armed(30), "repeated background state leaves the timer armed");
    f.setBackgroundMinutes(15);
    check(armed(15), "changing the interval in the background re-arms the timer");
    f.setBackgroundMinutes(0);
    check(!armed(15) && !refreshTimer->isActive(), "turning off background refresh stops the timer");
    f.setBackgroundMinutes(5);
    check(armed(5), "enabling background refresh in the background arms the timer");
    // The catch-up path: on activation the background timer is dropped
    // and the boundary-aligned refresh takes over straight away
    f.setApplicationActive(true);
    check(!armed(5) && refreshTimer->isActive(), "activation drops the background timer");

    f.setBackgroundMinutes(0);
    check(!f.lastRefresh().isValid(), "no timestamp before a successful refresh");
    const QDateTime requestStart = QDateTime::currentDateTime();
    QObject::connect(&f, &PriceFetcher::pricesChanged, [&]() {
        check(f.lastRefresh() >= requestStart,
              "successful refresh records the time with background refresh off");
        QVariantList bars = f.bars();
        printf("bars=%d\n", bars.size());

        // The API serves a rolling ~48 h window, so early quarter hours
        // of the local day may already have rolled out. Expect exactly
        // the entries the API provides for today.
        QDate today = QDate::currentDate();
        int expected = 0;
        QDateTime earliest;
        const QVariantList prices = f.prices();
        for (int i = 0; i < prices.size(); ++i) {
            QDateTime st = prices.at(i).toMap().value("start").toDateTime();
            if (st.date() == today) {
                ++expected;
                if (!earliest.isValid() || st < earliest)
                    earliest = st;
            }
        }
        check(expected >= 90, "API provides (nearly) the full day");
        check(bars.size() == expected,
              "all quarter hours available for today are shown");

        bool ascending = true;
        QDateTime prev;
        bool first = true;
        QDateTime dayStart;
        QDateTime dayEnd;
        for (int i = 0; i < bars.size(); ++i) {
            QDateTime st = bars.at(i).toMap().value("start").toDateTime();
            if (first) {
                dayStart = st;
                check(st == earliest, "first bar matches the earliest available entry");
                first = false;
            } else {
                if (st < prev)
                    ascending = false;
            }
            prev = st;
            dayEnd = st;
        }
        check(ascending, "bars in ascending time order");
        check(dayStart.date() == dayEnd.date(), "bars span a single local day");

        check(f.currentPrice() > 0 || f.currentPrice() < 0, "current price set");
        check(f.displayPrice() == f.currentPrice(),
              "display price equals spot price at 15 min resolution");
        check(f.minPrice() <= f.avgPrice() + 0.0001, "min <= avg");
        check(f.avgPrice() <= f.maxPrice() + 0.0001, "avg <= max");
        check(f.nowUntil().isValid() && f.nowUntil() > QDateTime::currentDateTime(),
              "forecast: current period end is in the future");
        // The chart window starts at the current price period: history
        // before "now" is dropped on every refresh, so there is nothing
        // to scroll back to. One minute of slack covers a period boundary
        // crossed between fetch and check.
        {
            const QVariantList all = f.allBars();
            check(all.size() > 0, "chart window is not empty");
            check(f.allNowIndex() == 0, "allNowIndex is the first bar");
            QDateTime st = all.at(0).toMap().value("start").toDateTime();
            QDateTime now2 = QDateTime::currentDateTime();
            check(st <= now2 && now2 < st.addSecs(15 * 60 + 60),
                  "first chart bar covers the current period");
            // The stats box must describe the same prices the chart shows
            double sum = 0.0;
            int n = 0;
            double mn = 0.0, mx = 0.0;
            for (int i = 0; i < all.size(); ++i) {
                const double p = all.at(i).toMap().value("price").toDouble();
                if (n == 0 || p < mn) mn = p;
                if (n == 0 || p > mx) mx = p;
                sum += p;
                n++;
            }
            check(n > 0 && qAbs(f.avgPrice() - sum / n) < 0.005,
                  "avg matches the chart window");
            check(qAbs(f.minPrice() - mn) < 0.005, "min matches the chart window");
            check(qAbs(f.maxPrice() - mx) < 0.005, "max matches the chart window");
            // The min/max carry their moment, the average its time span
            check(!f.minTimeText().isEmpty(), "min time text set");
            check(!f.maxTimeText().isEmpty(), "max time text set");
            check(!f.windowSpanText().isEmpty(), "window span text set");
            // The weekday abbreviation in the span/max text must match the
            // actual date (regression: dayOfWeek()-1 showed the previous day)
            {
                QDateTime lastStart = all.at(all.size() - 1).toMap().value("start").toDateTime();
                QDateTime lastEnd = lastStart.addSecs(15 * 60);
                static const char *const wd[] = { "Su", "Ma", "Ti", "Ke", "To", "Pe", "La" };
                const QString expect = QString::fromLatin1(wd[lastEnd.date().dayOfWeek() % 7]);
                const QByteArray msg = QString("window span weekday matches the actual end date (%1)").arg(expect).toLatin1();
                check(f.windowSpanText().endsWith(expect), msg.constData());
            }
            // The rolling 48 h API window extends about an hour past the
            // end of tomorrow (the UTC publication boundary); the data
            // is kept - future prices are never cut
            QDateTime lastStart = all.at(all.size() - 1).toMap().value("start").toDateTime();
            check(lastStart < QDateTime(QDate::currentDate().addDays(2), QTime(1, 0)),
                  "chart extends at most an hour past the end of tomorrow");
        }
        if (f.hasNextPrice()) {
            check(f.nextPriceStart().isValid() && f.nextPriceStart() >= f.nowUntil(),
                  "forecast: next price change is after the current period ends");
        }

        f.setResolution(60);
    });

    QObject::connect(&f, &PriceFetcher::resolutionChanged, [&]() {
        QVariantList bars = f.bars();
        printf("hourly bars=%d\n", bars.size());

        // Expect one bar per hour the API provides for today.
        QDate today = QDate::currentDate();
        int expectedHours = 0;
        int earliestHour = -1;
        const QVariantList prices = f.prices();
        for (int i = 0; i < prices.size(); ++i) {
            QDateTime st = prices.at(i).toMap().value("start").toDateTime();
            if (st.date() == today && st.time().minute() == 0) {
                ++expectedHours;
                if (earliestHour < 0 || st.time().hour() < earliestHour)
                    earliestHour = st.time().hour();
            }
        }
        check(bars.size() == expectedHours,
              "one hourly bar per hour available for today");
        if (bars.size() > 0) {
            QDateTime st = bars.at(0).toMap().value("start").toDateTime();
            check(st.time().hour() == earliestHour && st.time().minute() == 0,
                  "first hourly bar matches the earliest available hour");
        }
        // At 60 min resolution the displayed price is the ongoing hour's
        // average bar, whenever the current hour is found in the bars.
        if (f.nowIndex() >= 0 && f.nowIndex() < bars.size()) {
            double barPrice = bars.at(f.nowIndex()).toMap().value("price").toDouble();
            check(f.displayPrice() == barPrice,
                  "display price equals the ongoing hour bar at 60 min");
        }
        // The hourly chart window also starts at the current period.
        {
            const QVariantList all = f.allBars();
            check(all.size() > 0 && f.allNowIndex() == 0,
                  "hourly chart window starts at the current period");
            if (all.size() > 0) {
                QDateTime st = all.at(0).toMap().value("start").toDateTime();
                QDateTime now2 = QDateTime::currentDateTime();
                check(st <= now2 && now2 < st.addSecs(60 * 60 + 60),
                      "first hourly chart bar covers the current period");
            }
        }
        printf("\n%d checks, %d failures\n", g_checks, g_failures);
        exit(g_failures == 0 ? 0 : 1);
    });

    QTimer::singleShot(20000, [&]() {
        printf("TIMEOUT: no data received\n");
        exit(2);
    });

    f.refresh();
    return app.exec();
}
