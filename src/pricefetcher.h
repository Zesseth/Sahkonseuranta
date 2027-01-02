/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef PRICEFETCHER_H
#define PRICEFETCHER_H

#include <QObject>
#include <QVariantList>
#include <QDateTime>
#include <QNetworkReply>
#include <QTimer>

class QJsonArray;
class QNetworkAccessManager;
class QSocketNotifier;

class PriceFetcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool hasData READ hasData NOTIFY pricesChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(QDateTime lastRefresh READ lastRefresh NOTIFY lastRefreshChanged)
    Q_PROPERTY(QVariantList prices READ prices NOTIFY pricesChanged)
    Q_PROPERTY(QVariantList bars READ bars NOTIFY barsChanged)
    // The chart window starting at the current price period (history
    // before "now" is dropped on every refresh); bars covers the
    // selected day and feeds the day statistics
    Q_PROPERTY(QVariantList allBars READ allBars NOTIFY allBarsChanged)
    Q_PROPERTY(int allNowIndex READ allNowIndex NOTIFY allBarsChanged)
    Q_PROPERTY(double currentPrice READ currentPrice NOTIFY currentPriceChanged)
    // Price shown on the front page: the spot price at 15 min resolution,
    // or the average of the ongoing hour at 60 min resolution.
    Q_PROPERTY(double displayPrice READ displayPrice NOTIFY barsChanged)
    // Statistics over the chart window (current period onward), so the
    // numbers always match what the chart shows
    Q_PROPERTY(double avgPrice READ avgPrice NOTIFY statsChanged)
    Q_PROPERTY(double minPrice READ minPrice NOTIFY statsChanged)
    Q_PROPERTY(double maxPrice READ maxPrice NOTIFY statsChanged)
    // When the window minimum and maximum occur, and the time span the
    // average covers, formatted for display ("HH:mm", with the weekday
    // abbreviation appended when the moment is not today)
    Q_PROPERTY(QString minTimeText READ minTimeText NOTIFY statsChanged)
    Q_PROPERTY(QString maxTimeText READ maxTimeText NOTIFY statsChanged)
    Q_PROPERTY(QString windowSpanText READ windowSpanText NOTIFY statsChanged)
    Q_PROPERTY(int resolution READ resolution WRITE setResolution NOTIFY resolutionChanged)
    Q_PROPERTY(int nowIndex READ nowIndex NOTIFY barsChanged)
    // How long the current price level holds and what it changes into.
    // nowUntil is the end of the ongoing price period; nextPrice/nextPriceStart
    // describe the first following period with a different price (hasNextPrice).
    Q_PROPERTY(QDateTime nowUntil READ nowUntil NOTIFY nowPeriodChanged)
    Q_PROPERTY(bool hasNextPrice READ hasNextPrice NOTIFY nowPeriodChanged)
    Q_PROPERTY(double nextPrice READ nextPrice NOTIFY nowPeriodChanged)
    Q_PROPERTY(QDateTime nextPriceStart READ nextPriceStart NOTIFY nowPeriodChanged)

public:
    explicit PriceFetcher(QObject *parent = nullptr);
    ~PriceFetcher() override;

    bool loading() const;
    bool hasData() const;
    QString errorString() const;
    QDateTime lastRefresh() const;
    QVariantList prices() const;
    QVariantList bars() const;
    QVariantList allBars() const;
    int allNowIndex() const;
    double currentPrice() const;
    double displayPrice() const;
    double avgPrice() const;
    double minPrice() const;
    double maxPrice() const;
    QString minTimeText() const;
    QString maxTimeText() const;
    QString windowSpanText() const;
    int resolution() const;
    void setResolution(int res);
    int nowIndex() const;
    QDateTime nowUntil() const;
    bool hasNextPrice() const;
    double nextPrice() const;
    QDateTime nextPriceStart() const;

    Q_INVOKABLE void refresh();
    // While the app is active the prices are fetched right after every
    // quarter-hour boundary (when the spot price changes) and
    // immediately on activation; while in the background the refresh
    // is either paused or runs on the sparse interval selected by the
    // user (see setBackgroundMinutes)
    void setApplicationActive(bool active);
    // Optional sparse refresh while the app is in the background, so
    // the price number shown in the pause menu window thumbnail stays
    // current. Minutes: 0 = off (default), 15, 30 or 60. When the
    // app is already in the background the timer follows the new value
    // immediately.
    void setBackgroundMinutes(int minutes);

signals:
    void loadingChanged();
    void pricesChanged();
    // Bars for the selected day and the full chart window; distinct
    // signals so a future emit of one can never leave the other stale
    void barsChanged();
    void allBarsChanged();
    // Day statistics
    void statsChanged();
    void currentPriceChanged();
    // The ongoing period and the next price change
    void nowPeriodChanged();
    void errorStringChanged();
    void lastRefreshChanged();
    void resolutionChanged();

private:
    friend struct PriceFetcherTest;
    PriceFetcher(QObject *parent, bool useSuspendAwareTimer);
    enum class BackgroundRefresh { Ordinary, Retry };
    static int backgroundBoundaryDelayMs(const QTime &time, int minutes);
    void startRefresh(BackgroundRefresh kind);
    bool hasFreshReply() const;
    void onRequestTimeout(quint64 requestId);
    void onFinished(quint64 requestId);
    void onBackgroundTimeout();
    bool backgroundTimerDueWithin(int delayMs) const;
    void updatePrices(const QJsonArray &prices, const QDateTime &now);
    QVariantMap currentRawPrice(const QDateTime &now) const;
    void buildBars(const QDateTime &now, const QVariantMap &currentRawPrice);
    // Time the next auto-refresh a few seconds after the next
    // quarter-hour boundary; clamped to a valid interval
    void scheduleNextRefresh();
    void applyBackgroundSchedule(BackgroundRefresh kind = BackgroundRefresh::Ordinary);
    void stopBackgroundTimer();
    void scheduleBackgroundRetry(BackgroundRefresh failedKind);
    // Setters emit their NOTIFY signal only when the value changes
    void setLoading(bool loading);
    void setErrorString(const QString &err);

    QNetworkAccessManager *m_nam;
    QNetworkReply *m_reply = nullptr;
    quint64 m_requestId = 0;
    qint64 (*m_requestClockMs)();
    qint64 m_requestStartedMs = -1;
    QTimer *m_refreshTimer = nullptr;
    int m_backgroundTimerFd = -1;
    QSocketNotifier *m_backgroundNotifier = nullptr;
    bool m_applicationActive = true;
    const bool m_useSuspendAwareTimer;
    BackgroundRefresh m_scheduledBackgroundRefresh = BackgroundRefresh::Ordinary;
    BackgroundRefresh m_requestKind = BackgroundRefresh::Ordinary;
    int m_backgroundMinutes = 0; // minutes, 0 = off, 15/30/60
    bool m_loading = false;
    QDateTime m_lastRefresh;
    QString m_error;
    QVariantList m_prices;
    QVariantList m_bars;
    QVariantList m_allBars;
    int m_allNowIndex = -1;
    double m_currentPrice = 0.0;
    double m_avg = 0.0;
    double m_min = 0.0;
    double m_max = 0.0;
    QDateTime m_minTime;
    QDateTime m_maxTime;
    int m_resolution = 15;
    int m_nowIndex = -1;
    QDateTime m_nowUntil;
    bool m_hasNextPrice = false;
    double m_nextPrice = 0.0;
    QDateTime m_nextPriceStart;
};

#endif // PRICEFETCHER_H
