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
    Q_PROPERTY(bool widgetEnabled READ widgetEnabled WRITE setWidgetEnabled NOTIFY widgetEnabledChanged)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationsEnabledChanged)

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
    bool widgetEnabled() const;
    void setWidgetEnabled(bool enabled);
    bool notificationsEnabled() const;
    void setNotificationsEnabled(bool enabled);

signals:
    void cheapThresholdChanged();
    void expensiveThresholdChanged();
    void resolutionChanged();
    void widgetEnabledChanged();
    void notificationsEnabledChanged();

private:
    void load();
    void save();

    QString m_organization;
    QString m_application;
    double m_cheap = 5.0;      // c/kWh, green at or below this
    double m_expensive = 10.0; // c/kWh, red at or above this
    int m_resolution = 15;     // minutes, 15 or 60
    bool m_widgetEnabled = false; // Events View widget on/off, default off (issue #46)
    bool m_notificationsEnabled = false; // level-change notification, default off (issue #51)
};

#endif // SETTINGS_H
