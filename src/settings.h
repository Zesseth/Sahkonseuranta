/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <QObject>
#include <QString>

// User-adjustable settings persisted via QSettings. Thresholds are in
// cents per kWh; the traffic-light ball and chart bars are colored by
// comparing the price against them.
class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double cheapThreshold READ cheapThreshold WRITE setCheapThreshold NOTIFY cheapThresholdChanged)
    Q_PROPERTY(double expensiveThreshold READ expensiveThreshold WRITE setExpensiveThreshold NOTIFY expensiveThresholdChanged)
    Q_PROPERTY(int resolution READ resolution WRITE setResolution NOTIFY resolutionChanged)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationsEnabledChanged)
    // Optional sparse refresh while the app runs in the background, so
    // the price shown in the pause menu window thumbnail stays current.
    // Minutes: 0 = off (default), 15, 30 or 60.
    Q_PROPERTY(int backgroundMinutes READ backgroundMinutes WRITE setBackgroundMinutes NOTIFY backgroundMinutesChanged)

public:
    explicit Settings(QObject *parent = nullptr,
                       const QString &organization = QStringLiteral("fi.zesseth"),
                       const QString &application = QStringLiteral("sahkonseuranta"));

    static QString settingsFilePath(const QString &organization,
                                    const QString &application);

    double cheapThreshold() const;
    void setCheapThreshold(double value);
    double expensiveThreshold() const;
    void setExpensiveThreshold(double value);
    int resolution() const;
    void setResolution(int res);
    bool notificationsEnabled() const;
    void setNotificationsEnabled(bool enabled);
    int backgroundMinutes() const;
    void setBackgroundMinutes(int minutes);

signals:
    void cheapThresholdChanged();
    void expensiveThresholdChanged();
    void resolutionChanged();
    void notificationsEnabledChanged();
    void backgroundMinutesChanged();

private:
    void load();
    void save();

    QString m_organization;
    QString m_application;
    double m_cheap = 5.0;      // c/kWh, green at or below this
    double m_expensive = 10.0; // c/kWh, red at or above this
    int m_resolution = 15;     // minutes, 15 or 60
    bool m_notificationsEnabled = false; // level-change notification, default off (issue #51)
    int m_backgroundMinutes = 0; // minutes, 0 = off, 15/30/60
};

#endif // SETTINGS_H
