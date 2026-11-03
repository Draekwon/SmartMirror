#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

// ---------------------------------------------------------------------------
// What the screen shows, as bindable properties.
//
// CClimateController reports through signals and has no Q_PROPERTYs, which is the
// right shape for a driver but not for QML: a binding needs a property with a
// NOTIFY signal to re-evaluate on. This class is the adapter. It also keeps
// the state the driver deliberately doesn't -- whether we have a reading yet,
// when it arrived, and whether the *latest* attempt failed -- so the QML can
// show a stale value as stale instead of silently showing the last good one.
//
// QML_UNCREATABLE: there is exactly one, built in main.cpp and handed to
// Main.qml as a required property. QML_ELEMENT is still needed so QML knows
// the type well enough to declare `required property ClimateReadout readout`.
// ---------------------------------------------------------------------------
class ClimateReadout : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Constructed in main.cpp and passed in as a required property.")

    Q_PROPERTY(bool hasReading READ hasReading NOTIFY readingChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY readingChanged)
    Q_PROPERTY(double humidity READ humidity NOTIFY readingChanged)
    Q_PROPERTY(QDateTime lastReadingTime READ lastReadingTime NOTIFY readingChanged)
    Q_PROPERTY(int readingCount READ readingCount NOTIFY readingChanged)

    // failing tracks the latest attempt only. lastError and errorCount are
    // kept after a recovery, so an intermittent fault stays visible on screen
    // even if you weren't looking at the moment it happened.
    Q_PROPERTY(bool failing READ failing NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY statusChanged)

    Q_PROPERTY(int intervalSeconds READ intervalSeconds CONSTANT)

public:
    explicit ClimateReadout(int intervalSeconds, QObject *parent = nullptr);

    bool hasReading() const { return m_readingCount > 0; }
    double temperature() const { return m_temperature; }
    double humidity() const { return m_humidity; }
    QDateTime lastReadingTime() const { return m_lastReadingTime; }
    int readingCount() const { return m_readingCount; }

    bool failing() const { return m_failing; }
    QString lastError() const { return m_lastError; }
    int errorCount() const { return m_errorCount; }

    int intervalSeconds() const { return m_intervalSeconds; }

    // Signatures match CClimateController's signals so they connect directly.
    void setReading(double temperature, double humidity);
    void setError(const QString &message);

signals:
    void readingChanged();
    void statusChanged();

private:
    double m_temperature = 0.0;
    double m_humidity = 0.0;
    QDateTime m_lastReadingTime;
    int m_readingCount = 0;

    bool m_failing = false;
    QString m_lastError;
    int m_errorCount = 0;

    const int m_intervalSeconds;
};
