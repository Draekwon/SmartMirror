#include "ClimateReadout.h"

ClimateReadout::ClimateReadout(int intervalSeconds, QObject *parent)
    : QObject(parent), m_intervalSeconds(intervalSeconds)
{
}

void ClimateReadout::setReading(double temperature, double humidity)
{
    m_temperature = temperature;
    m_humidity = humidity;
    m_lastReadingTime = QDateTime::currentDateTime();
    ++m_readingCount;
    emit readingChanged();

    if (m_failing) {
        m_failing = false;
        emit statusChanged();
    }
}

void ClimateReadout::setError(const QString &message)
{
    m_failing = true;
    m_lastError = message;
    ++m_errorCount;
    emit statusChanged();
}
