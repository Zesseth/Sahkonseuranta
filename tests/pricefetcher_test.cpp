/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "pricefetcher.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QBuffer>
#include <QFile>
#include <QPointer>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#ifdef Q_OS_LINUX
#include <sys/timerfd.h>
#include <time.h>
#endif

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

qint64 g_requestTimeMs = 0;
qint64 simulatedRequestClockMs() { return g_requestTimeMs; }

class TestReply : public QNetworkReply
{
public:
    explicit TestReply(QObject *parent) : QNetworkReply(parent) { open(ReadOnly); }
    int aborts = 0;

    void abort() override
    {
        ++aborts;
        setError(QNetworkReply::OperationCanceledError, QStringLiteral("test abort"));
        setFinished(true);
        emit finished();
    }

    void succeed()
    {
        m_body.setData("{\"prices\":[]}");
        m_body.open(ReadOnly);
        setFinished(true);
        emit finished();
    }

    qint64 bytesAvailable() const override
    {
        return m_body.bytesAvailable() + QNetworkReply::bytesAvailable();
    }
    qint64 readData(char *data, qint64 size) override { return m_body.read(data, size); }

private:
    QBuffer m_body;
};

class TestNetwork : public QNetworkAccessManager
{
public:
    explicit TestNetwork(QObject *parent) : QNetworkAccessManager(parent) {}
    int requests = 0;
    bool finishImmediately = false;

protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &, QIODevice *) override
    {
        ++requests;
        auto *reply = new TestReply(this);
        if (finishImmediately)
            reply->succeed();
        return reply;
    }
};

QJsonObject rawPrice(const QDateTime &start, const QDateTime &end)
{
    return {{"startDate", start.toUTC().toString(Qt::ISODate)},
            {"endDate", end.toUTC().toString(Qt::ISODate)}, {"price", 0.0}};
}
}

struct PriceFetcherTest
{
    static void timing()
    {
        check(PriceFetcher::backgroundBoundaryDelayMs(QTime(12, 14, 59, 999), 15) == 5001,
              "15 min: just before a boundary waits for the offset");
        check(PriceFetcher::backgroundBoundaryDelayMs(QTime(12, 15), 15) == 905000,
              "15 min: an exact boundary schedules the next quarter");
        check(PriceFetcher::backgroundBoundaryDelayMs(QTime(12, 16), 30) == 845000,
              "30 min: aligns to the half hour rather than adding 30 minutes");
        check(PriceFetcher::backgroundBoundaryDelayMs(QTime(12, 30), 60) == 1805000,
              "60 min: aligns to the full hour rather than adding 60 minutes");
        check(PriceFetcher::backgroundBoundaryDelayMs(QTime(23, 59, 59, 999), 60) == 5001,
              "60 min: delay crosses midnight with millisecond precision");
    }

    static void freshness()
    {
        PriceFetcher f;
        f.setResolution(60);
        const QDateTime hour(QDate(2026, 12, 1), QTime(12, 0), Qt::UTC);
        const QDateTime quarter = hour.addSecs(15 * 60);
        const QDateTime next = quarter.addSecs(15 * 60);
        const QJsonArray gaps{rawPrice(hour, quarter), rawPrice(next, next.addSecs(15 * 60))};
        f.updatePrices(gaps, hour);
        check(f.lastRefresh() == hour, "raw coverage starts inclusively (zero price is valid)");
        f.updatePrices(gaps, quarter);
        check(f.nowIndex() >= 0, "hourly bar still spans the missing raw quarter");
        check(f.lastRefresh() == hour, "raw end is exclusive and the gap does not advance the timestamp");
        f.updatePrices(gaps, next);
        check(f.lastRefresh() == next, "next covered quarter advances the timestamp");
    }

    static int remainingMs(const PriceFetcher &f)
    {
#ifdef Q_OS_LINUX
        if (f.m_backgroundTimerFd >= 0) {
            itimerspec timer = {};
            if (f.m_refreshTimer->isActive() || timerfd_gettime(f.m_backgroundTimerFd, &timer) != 0
                || timer.it_interval.tv_sec != 0 || timer.it_interval.tv_nsec != 0)
                return -1;
            return timer.it_value.tv_sec * 1000 + timer.it_value.tv_nsec / 1000000;
        }
#endif
        return f.m_refreshTimer->remainingTime();
    }

    static bool setBackgroundTimerDelay(PriceFetcher &f, int delayMs)
    {
#ifdef Q_OS_LINUX
        if (f.m_backgroundTimerFd >= 0) {
            // For a due deadline, make the one-shot readable rather than disarming it.
            itimerspec timer = {};
            timer.it_value.tv_sec = delayMs / 1000;
            timer.it_value.tv_nsec = delayMs == 0 ? 1 : (delayMs % 1000) * 1000000;
            if (timerfd_settime(f.m_backgroundTimerFd, 0, &timer, nullptr) != 0)
                return false;
        } else
#endif
        {
            f.m_refreshTimer->start(delayMs);
        }
        return true;
    }

    static bool expireBackgroundTimer(PriceFetcher &f)
    {
        return setBackgroundTimerDelay(f, 0);
    }

    static bool expireAndWaitForRequest(PriceFetcher &f)
    {
        if (!expireBackgroundTimer(f))
            return false;
        QEventLoop loop;
        QObject::connect(&f, &PriceFetcher::loadingChanged, &loop, &QEventLoop::quit);
        QTimer::singleShot(1000, &loop, &QEventLoop::quit);
        loop.exec();
        return f.loading();
    }

    static TestNetwork *installTestNetwork(PriceFetcher &f)
    {
        delete f.m_nam;
        auto *network = new TestNetwork(&f);
        f.m_nam = network;
        f.m_requestClockMs = simulatedRequestClockMs;
        g_requestTimeMs = 0;
        return network;
    }

#ifdef Q_OS_LINUX
    static void checkTimerFdClock(int fd)
    {
        if (fd < 0) {
            puts("SKIP: timerfd clock id (timerfd backend unavailable)");
            return;
        }
        QFile info(QStringLiteral("/proc/self/fdinfo/%1").arg(fd));
        if (!info.open(QIODevice::ReadOnly)) {
            printf("SKIP: timerfd clock id (%s)\n", qPrintable(info.errorString()));
            return;
        }
        QByteArray line;
        while (!(line = info.readLine()).isEmpty()) {
            if (line.startsWith("clockid:")) {
                bool valid = false;
                const int clockId = line.mid(sizeof("clockid:") - 1).trimmed().toInt(&valid);
                printf("timerfd clockid: %s\n", line.mid(sizeof("clockid:") - 1).trimmed().constData());
                check(valid && clockId == CLOCK_BOOTTIME, "timerfd uses CLOCK_BOOTTIME");
                return;
            }
        }
        puts("SKIP: timerfd clock id (fdinfo provides no clockid field)");
    }
#endif

    static void scheduling(bool useSuspendAwareTimer)
    {
        PriceFetcher f(nullptr, useSuspendAwareTimer);
        auto *network = installTestNetwork(f);
        auto ordinaryArmed = [&](int minutes) {
            const int remaining = remainingMs(f);
            const int delay = PriceFetcher::backgroundBoundaryDelayMs(QTime::currentTime(), minutes);
            // Allow time elapsed between arming and checking, including a
            // wall clock boundary crossed between those two operations.
            const int interval = minutes * 60 * 1000;
            const int difference = qAbs(delay - remaining) % interval;
            return f.m_scheduledBackgroundRefresh == PriceFetcher::BackgroundRefresh::Ordinary
                    && remaining > 0 && (difference < 1000 || difference > interval - 1000);
        };
        auto retryArmed = [&]() {
            const int remaining = remainingMs(f);
            return f.m_scheduledBackgroundRefresh == PriceFetcher::BackgroundRefresh::Retry
                    && remaining > 59000 && remaining <= 60000;
        };

        check(f.m_refreshTimer->isActive() && f.m_backgroundTimerFd < 0, "foreground uses only QTimer");
        f.setBackgroundMinutes(30);
        check(f.m_backgroundTimerFd < 0, "changing the setting while active leaves foreground scheduling alone");
        f.setApplicationActive(false);
        printf("background timer backend: %s\n", f.m_backgroundTimerFd >= 0 ? "timerfd" : "QTimer");
#ifdef Q_OS_LINUX
        if (useSuspendAwareTimer)
            checkTimerFdClock(f.m_backgroundTimerFd);
#endif
        check(useSuspendAwareTimer ? remainingMs(f) > 0 : f.m_refreshTimer->isActive(),
              useSuspendAwareTimer ? "normal timer path is armed" : "forced fallback uses QTimer");
        check(ordinaryArmed(30), "inactive timer targets the next aligned 30 min boundary");
        f.setApplicationActive(false);
        check(ordinaryArmed(30), "repeated inactive state leaves background schedule armed");
        f.setBackgroundMinutes(15);
        check(ordinaryArmed(15), "changing inactive interval realigns the schedule");
        f.setBackgroundMinutes(0);
        check(!f.m_refreshTimer->isActive() && f.m_backgroundTimerFd < 0, "off cancels both backends");
        f.setBackgroundMinutes(60);
        check(ordinaryArmed(60), "enabling background refresh arms the next hour");

        if (!expireAndWaitForRequest(f)) {
            check(false, "expired ordinary timer starts a request");
            return;
        }
        QCoreApplication::processEvents();
        check(network->requests == 1 && ordinaryArmed(60), "overdue timer starts just one catch-up and realigns");
        if (!setBackgroundTimerDelay(f, 120000)) {
            check(false, "can arm an ordinary boundary farther away than the retry");
            return;
        }
        f.m_reply->abort();
        check(retryArmed(), "ordinary failure arms one retry when the ordinary boundary is farther away");
        if (!expireAndWaitForRequest(f)) {
            check(false, "expired retry timer starts a request");
            return;
        }
        check(network->requests == 2, "retry timeout starts one request");
        f.m_reply->abort();
        check(ordinaryArmed(60), "failed retry restores ordinary scheduling");
        if (!expireAndWaitForRequest(f)) {
            check(false, "next ordinary timer starts a request after failed retry");
            return;
        }
        if (!setBackgroundTimerDelay(f, 120000)) {
            check(false, "can arm a later ordinary boundary farther away than the retry");
            return;
        }
        f.m_reply->abort();
        check(network->requests == 3 && retryArmed(), "a later ordinary failure gets its own retry");
        if (!expireAndWaitForRequest(f)) {
            check(false, "later retry timer starts a request");
            return;
        }
        f.setApplicationActive(true);
        check(network->requests == 4 && f.m_backgroundTimerFd < 0 && f.m_refreshTimer->isActive(),
              "activation cancels background scheduling without duplicating an in-flight catch-up");
        f.m_reply->abort();
        check(f.m_refreshTimer->interval() <= 15 * 60 * 1000 + 5000,
              "failure after activation keeps the foreground cadence");
    }

    static void requestAge(bool useSuspendAwareTimer)
    {
        using Kind = PriceFetcher::BackgroundRefresh;
        PriceFetcher f(nullptr, useSuspendAwareTimer);
        auto *network = installTestNetwork(f);
        f.setBackgroundMinutes(30);
        f.setApplicationActive(false);
        f.onBackgroundTimeout();
        const quint64 firstId = f.m_requestId;
        QPointer<TestReply> first = static_cast<TestReply *>(f.m_reply);

        g_requestTimeMs = 19999;
        // Use the retry marker to distinguish real dispatch from a timer
        // that is still pending: skipping for a fresh reply realigns it.
        f.applyBackgroundSchedule(Kind::Retry);
        if (!expireBackgroundTimer(f)) {
            check(false, "can expire the timer while a fresh reply is in flight");
            return;
        }
        QCoreApplication::processEvents();
        check(network->requests == 1 && f.m_reply == first && first && first->aborts == 0
              && f.m_scheduledBackgroundRefresh == Kind::Ordinary && remainingMs(f) > 0,
              "background timeout keeps a fresh reply and rearms the ordinary boundary");

        g_requestTimeMs = 20000;
        if (!expireBackgroundTimer(f)) {
            check(false, "can expire the timer while an overdue reply is in flight");
            return;
        }
        QCoreApplication::processEvents();
        check(network->requests == 2 && f.m_reply && f.m_reply != first && first && first->aborts == 1
              && f.loading() && f.errorString().isEmpty()
              && f.m_scheduledBackgroundRefresh == Kind::Ordinary && remainingMs(f) > 0,
              "background timeout replaces overdue reply once without retrying its abort");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        const auto *catchUp = f.m_reply;
        f.onRequestTimeout(firstId);
        f.onFinished(firstId);
        check(!first && network->requests == 2 && f.m_reply == catchUp && f.loading(),
              "deleted reply's timeout and completion cannot affect the replacement");
        f.setApplicationActive(true);
        check(network->requests == 2 && f.m_reply == catchUp && f.m_backgroundTimerFd < 0
              && f.m_refreshTimer->isActive(),
              "activation after background dispatch keeps the fresh catch-up");

        f.setApplicationActive(false);
        g_requestTimeMs = 40000;
        auto *stale = static_cast<TestReply *>(f.m_reply);
        f.setApplicationActive(true);
        f.onBackgroundTimeout();
        check(network->requests == 3 && f.m_reply && f.m_reply != stale && stale && stale->aborts == 1
              && f.errorString().isEmpty() && f.m_backgroundTimerFd < 0 && f.m_refreshTimer->isActive(),
              "activation replaces an overdue reply once and ignores delayed background dispatch");
        f.onRequestTimeout(f.m_requestId);
        check(network->requests == 3 && !f.m_reply && !f.loading() && !f.errorString().isEmpty()
              && f.m_refreshTimer->isActive(),
              "replacement's own timeout takes the normal foreground failure path");

        network->finishImmediately = true;
        f.setApplicationActive(false);
        f.onBackgroundTimeout();
        f.onRequestTimeout(f.m_requestId);
        check(network->requests == 4 && !f.m_reply && !f.loading() && f.errorString().isEmpty()
              && f.m_scheduledBackgroundRefresh == Kind::Ordinary && remainingMs(f) > 0,
              "immediate success clears the reply and leaves the ordinary boundary armed");
    }

    static void unavailableRequestClock()
    {
        PriceFetcher f(nullptr, false);
        auto *network = installTestNetwork(f);
        g_requestTimeMs = -1;
        f.setApplicationActive(false);
        f.refresh();
        g_requestTimeMs = 20000;
        f.setApplicationActive(true);
        check(network->requests == 1 && f.loading(),
              "unavailable start clock does not compare ages across clocks");
        f.onRequestTimeout(f.m_requestId);
        check(network->requests == 1 && !f.m_reply && !f.loading(),
              "unavailable request clock retains normal timeout behavior");
    }

    static void ordinaryDeadlineBeforeRetry(bool useSuspendAwareTimer, int ordinaryDelayMs)
    {
        using Kind = PriceFetcher::BackgroundRefresh;
        PriceFetcher f(nullptr, useSuspendAwareTimer);
        auto *network = installTestNetwork(f);
        f.setBackgroundMinutes(60);
        f.setApplicationActive(false);
        f.onBackgroundTimeout();
        if (!setBackgroundTimerDelay(f, ordinaryDelayMs)) {
            check(false, "can arm an ordinary deadline at or before the proposed retry");
            return;
        }
        const int beforeFailure = remainingMs(f);
        f.onRequestTimeout(f.m_requestId);
        const int afterFailure = remainingMs(f);
        check(network->requests == 1 && !f.loading() && !f.errorString().isEmpty()
              && f.m_scheduledBackgroundRefresh == Kind::Ordinary
              && beforeFailure > 0 && afterFailure > 0 && afterFailure <= beforeFailure,
              ordinaryDelayMs < 60000 ? "failure preserves the earlier, still-pending ordinary deadline"
                                      : "failure preserves an ordinary deadline at the retry threshold");
        const bool dispatched = expireAndWaitForRequest(f);
        check(dispatched && network->requests == 2 && f.m_requestKind == Kind::Ordinary,
              "preserved deadline dispatches exactly one ordinary catch-up, not a retry");
    }

    static void requestTimeoutBeforeBackgroundTimer(bool useSuspendAwareTimer)
    {
        PriceFetcher f(nullptr, useSuspendAwareTimer);
        auto *network = installTestNetwork(f);
        f.setBackgroundMinutes(60);
        f.setApplicationActive(false);
        f.onBackgroundTimeout();
        g_requestTimeMs = 20000;
        if (!expireBackgroundTimer(f)) {
            check(false, "can make the background timer due before its dispatch");
            return;
        }
        f.onRequestTimeout(f.m_requestId);
        check(network->requests == 1 && !f.loading() && f.backgroundTimerDueWithin(0)
              && f.m_scheduledBackgroundRefresh == PriceFetcher::BackgroundRefresh::Ordinary,
              "request timeout delivered first does not replace a due boundary with a retry");
        QCoreApplication::processEvents();
        check(network->requests == 2 && f.loading() && remainingMs(f) > 0,
              "due background timer still dispatches one catch-up after the timeout");
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    PriceFetcherTest::timing();
    PriceFetcherTest::freshness();
    PriceFetcherTest::scheduling(false);
    PriceFetcherTest::requestAge(false);
    PriceFetcherTest::requestTimeoutBeforeBackgroundTimer(false);
    PriceFetcherTest::ordinaryDeadlineBeforeRetry(false, 45000);
    PriceFetcherTest::ordinaryDeadlineBeforeRetry(false, 60000);
    PriceFetcherTest::unavailableRequestClock();
#ifdef Q_OS_LINUX
    PriceFetcherTest::scheduling(true);
    PriceFetcherTest::requestAge(true);
    PriceFetcherTest::requestTimeoutBeforeBackgroundTimer(true);
    PriceFetcherTest::ordinaryDeadlineBeforeRetry(true, 45000);
    PriceFetcherTest::ordinaryDeadlineBeforeRetry(true, 60000);
#endif
    if (app.arguments().contains(QStringLiteral("--offline"))) {
        printf("\n%d checks, %d failures\n", g_checks, g_failures);
        return g_failures == 0 ? 0 : 1;
    }

    PriceFetcher f;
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
            // The weekday abbreviation in the span text must match the
            // actual date when shown (regression: dayOfWeek()-1 showed the
            // previous day). timeText() omits the weekday when the moment is
            // today or an already-passed clock time tomorrow, so mirror that
            // rule here instead of always expecting the weekday.
            {
                QDateTime lastStart = all.at(all.size() - 1).toMap().value("start").toDateTime();
                QDateTime lastEnd = lastStart.addSecs(15 * 60);
                static const char *const wd[] = { "Su", "Ma", "Ti", "Ke", "To", "Pe", "La" };
                const QString expect = QString::fromLatin1(wd[lastEnd.date().dayOfWeek() % 7]);
                const QDate today = QDate::currentDate();
                const bool weekdayShown = lastEnd.date() != today
                    && !(lastEnd.date() == today.addDays(1)
                         && lastEnd.time() < QTime::currentTime());
                const QByteArray msg = QString("window span weekday matches the actual end date (%1)").arg(expect).toLatin1();
                check(f.windowSpanText().endsWith(expect) == weekdayShown, msg.constData());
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
