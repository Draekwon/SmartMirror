#include "MirrorState.h"

#include <QDebug>

// Each setter updates data and freshness first and emits last: slots run
// synchronously inside emit, so a consumer reacting to the signal must find
// the object already consistent (PLAN.md §6, pitfall 17).

CMirrorState::CMirrorState(QObject* parent)
    : QObject(parent)
{
}

void CMirrorState::MarkSuccess(SFreshness& oFreshness)
{
    oFreshness.oLastSuccess = QDateTime::currentDateTimeUtc();
}

void CMirrorState::MarkError(SFreshness& oFreshness, const QString& sMessage)
{
    oFreshness.oLastError = QDateTime::currentDateTimeUtc();
    oFreshness.sLastError = sMessage;
}

// --- settings ------------------------------------------------------------------

const SPresentationSettings& CMirrorState::GetSettings() const
{
    return m_oSettings;
}

void CMirrorState::SetSettings(const SPresentationSettings& oSettings)
{
    m_oSettings = oSettings;
    emit SettingsChanged();
}

// --- presence --------------------------------------------------------------------

bool CMirrorState::IsAwake() const
{
    return m_bAwake;
}

void CMirrorState::SetAwake(bool bAwake)
{
    if (m_bAwake == bAwake)
    {
        return;
    }
    m_bAwake = bAwake;
    emit AwakeChanged(m_bAwake);
}

// --- destination mode ----------------------------------------------------------

const QString& CMirrorState::GetDestinationMode() const
{
    return m_sDestinationMode;
}

void CMirrorState::SetDestinationMode(const QString& sMode)
{
    if (m_sDestinationMode == sMode)
    {
        return;
    }
    m_sDestinationMode = sMode;
    emit DestinationModeChanged();
}

// --- indoor climate ----------------------------------------------------------------

const std::optional<SClimateReading>& CMirrorState::GetClimate() const
{
    return m_oClimate;
}

const SFreshness& CMirrorState::GetClimateFreshness() const
{
    return m_oClimateFreshness;
}

void CMirrorState::SetClimate(const SClimateReading& oReading)
{
    m_oClimate = oReading;
    MarkSuccess(m_oClimateFreshness);
    emit ClimateChanged();
}

void CMirrorState::SetClimateError(const QString& sMessage)
{
    MarkError(m_oClimateFreshness, sMessage);
    emit ClimateChanged();
}

// --- Pi health ---------------------------------------------------------------------

const std::optional<SPiHealth>& CMirrorState::GetPiHealth() const
{
    return m_oPiHealth;
}

const SFreshness& CMirrorState::GetPiHealthFreshness() const
{
    return m_oPiHealthFreshness;
}

void CMirrorState::SetPiHealth(const SPiHealth& oHealth)
{
    m_oPiHealth = oHealth;
    MarkSuccess(m_oPiHealthFreshness);
    emit PiHealthChanged();
}

void CMirrorState::SetPiHealthError(const QString& sMessage)
{
    MarkError(m_oPiHealthFreshness, sMessage);
    emit PiHealthChanged();
}

// --- weather -------------------------------------------------------------------------

const std::optional<SWeather>& CMirrorState::GetWeather() const
{
    return m_oWeather;
}

const SFreshness& CMirrorState::GetWeatherFreshness() const
{
    return m_oWeatherFreshness;
}

void CMirrorState::SetWeather(const SWeather& oWeather)
{
    m_oWeather = oWeather;
    MarkSuccess(m_oWeatherFreshness);
    emit WeatherChanged();
}

void CMirrorState::SetWeatherError(const QString& sMessage)
{
    MarkError(m_oWeatherFreshness, sMessage);
    emit WeatherChanged();
}

// --- transit -------------------------------------------------------------------------

const QList<STransitStop>& CMirrorState::GetTransitStops() const
{
    return m_aTransitStops;
}

SFreshness CMirrorState::GetTransitFreshness(const QString& sStopKey) const
{
    return m_mTransitFreshness.value(sStopKey);
}

int CMirrorState::FindStop(const QString& sStopKey) const
{
    for (int nIndex = 0; nIndex < m_aTransitStops.size(); ++nIndex)
    {
        if (m_aTransitStops.at(nIndex).sKey == sStopKey)
        {
            return nIndex;
        }
    }
    return -1;
}

void CMirrorState::SetTransitStops(const QList<STransitStop>& aStops)
{
    QList<STransitStop> aNewStops;
    QMap<QString, SFreshness> mNewFreshness;

    for (const STransitStop& oConfigured : aStops)
    {
        STransitStop oStop = oConfigured;
        const int nOld = FindStop(oStop.sKey);
        oStop.aDepartures = nOld >= 0 ? m_aTransitStops.at(nOld).aDepartures : QList<SDeparture>();
        aNewStops.append(oStop);

        if (m_mTransitFreshness.contains(oStop.sKey))
        {
            mNewFreshness.insert(oStop.sKey, m_mTransitFreshness.value(oStop.sKey));
        }
    }

    m_aTransitStops = aNewStops;
    m_mTransitFreshness = mNewFreshness;
    emit TransitChanged();
}

void CMirrorState::SetDepartures(const QString& sStopKey, const QList<SDeparture>& aDepartures)
{
    const int nIndex = FindStop(sStopKey);
    if (nIndex < 0)
    {
        qWarning() << "CMirrorState::SetDepartures: no configured stop" << sStopKey;
        return;
    }
    m_aTransitStops[nIndex].aDepartures = aDepartures;
    MarkSuccess(m_mTransitFreshness[sStopKey]);
    emit TransitChanged();
}

void CMirrorState::SetDeparturesError(const QString& sStopKey, const QString& sMessage)
{
    if (FindStop(sStopKey) < 0)
    {
        qWarning() << "CMirrorState::SetDeparturesError: no configured stop" << sStopKey;
        return;
    }
    MarkError(m_mTransitFreshness[sStopKey], sMessage);
    emit TransitChanged();
}

// --- warnings ------------------------------------------------------------------------

QList<SWarning> CMirrorState::GetWarnings(EWarningSource eSource) const
{
    return m_mWarnings.value(eSource);
}

SFreshness CMirrorState::GetWarningsFreshness(EWarningSource eSource) const
{
    return m_mWarningsFreshness.value(eSource);
}

void CMirrorState::SetWarnings(EWarningSource eSource, const QList<SWarning>& aWarnings)
{
    m_mWarnings.insert(eSource, aWarnings);
    MarkSuccess(m_mWarningsFreshness[eSource]);
    emit WarningsChanged();
}

void CMirrorState::SetWarningsError(EWarningSource eSource, const QString& sMessage)
{
    MarkError(m_mWarningsFreshness[eSource], sMessage);
    emit WarningsChanged();
}
