#include "MirrorAdapter.h"
#include "DepartureModel.h"
#include "MirrorState.h"
#include "ViewHelpers.h"

#include <QTime>
#include <QVariantMap>

#include <limits>

CMirrorAdapter::CMirrorAdapter(const CMirrorState& oMirrorState, QObject* parent)
    : QObject(parent)
    , m_oMirrorState(oMirrorState)
    , m_oNow(QDateTime::currentDateTimeUtc())
    , m_oForecastModel(this)
    , m_oStopModel(this)
    , m_oWarningsModel(this)
{
    // Each change in MirrorState refreshes the groups that show it; the status
    // bar shows a little of everything, so it follows every domain.
    connect(&m_oMirrorState, &CMirrorState::SettingsChanged, this, &CMirrorAdapter::RefreshAll);
    connect(&m_oMirrorState, &CMirrorState::AwakeChanged, this, &CMirrorAdapter::awakeChanged);
    connect(&m_oMirrorState, &CMirrorState::DestinationModeChanged, this, &CMirrorAdapter::RefreshMode);
    connect(&m_oMirrorState, &CMirrorState::ClimateChanged, this, [this]() {
        RefreshClimate();
        RefreshStatus();
    });
    connect(&m_oMirrorState, &CMirrorState::PiHealthChanged, this, &CMirrorAdapter::RefreshStatus);
    connect(&m_oMirrorState, &CMirrorState::WeatherChanged, this, [this]() {
        RefreshWeather();
        RefreshStatus();
    });
    connect(&m_oMirrorState, &CMirrorState::TransitChanged, this, [this]() {
        RefreshTransit();
        RefreshStatus();
    });
    connect(&m_oMirrorState, &CMirrorState::WarningsChanged, this, [this]() {
        RefreshWarnings();
        RefreshStatus();
    });

    RefreshAll();
}

double CMirrorAdapter::OrNaN(const std::optional<double>& oValue)
{
    return oValue.value_or(std::numeric_limits<double>::quiet_NaN());
}

bool CMirrorAdapter::awake() const
{
    return m_oMirrorState.IsAwake();
}

void CMirrorAdapter::requestAwakeToggle()
{
    emit awakeToggleRequested();
}

void CMirrorAdapter::Tick(const QDateTime& oNowUtc)
{
    m_oNow = oNowUtc;
    emit nowChanged();
    RefreshAll();
}

void CMirrorAdapter::RefreshAll()
{
    RefreshMode();
    RefreshClimate();
    RefreshWeather();
    RefreshTransit();
    RefreshWarnings();
    RefreshStatus();
}

void CMirrorAdapter::RefreshMode()
{
    // "work" -> "Work". Empty stays empty, and the clock block then shows
    // the date alone.
    const QString& sMode = m_oMirrorState.GetDestinationMode();
    const QString sLabel = sMode.isEmpty() ? QString() : sMode.left(1).toUpper() + sMode.mid(1);
    if (sLabel != m_sModeLabel)
    {
        m_sModeLabel = sLabel;
        emit modeLabelChanged();
    }
}

void CMirrorAdapter::RefreshStatus()
{
    const SPresentationSettings& oSettings = m_oMirrorState.GetSettings();
    SStatusView oView;

    // One health dot per domain that has reported anything at all. A domain
    // with no provider yet stays invisible instead of showing a dot that
    // means nothing.
    const auto AddHealth = [&oView](const QString& sLabel, int nState) {
        oView.lHealth.append(QVariantMap{ { QStringLiteral("label"), sLabel },
                                          { QStringLiteral("state"), nState } });
    };

    // Transit has a freshness per stop: the worst state counts, and the age
    // shown is that of the stop updated longest ago.
    bool bTransitReported = false;
    for (const STransitStop& oStop : m_oMirrorState.GetTransitStops())
    {
        const SFreshness oFreshness = m_oMirrorState.GetTransitFreshness(oStop.sKey);
        if (!HasReported(oFreshness))
        {
            continue;
        }
        bTransitReported = true;
        oView.nTransitState = qMax(oView.nTransitState,
                                   ViewState(oFreshness, oSettings.nTransitStaleSeconds, m_oNow));
        if (oFreshness.oLastSuccess.isValid())
        {
            const int nAge = static_cast<int>(qMax<qint64>(0, oFreshness.oLastSuccess.secsTo(m_oNow)));
            oView.nTransitAgeSeconds = qMax(oView.nTransitAgeSeconds, nAge);
        }
    }
    oView.bTransitStale = oView.nTransitAgeSeconds > oSettings.nTransitStaleSeconds;
    if (bTransitReported)
    {
        AddHealth(QStringLiteral("Transit"), oView.nTransitState);
    }

    const SFreshness& oWeatherFreshness = m_oMirrorState.GetWeatherFreshness();
    if (HasReported(oWeatherFreshness))
    {
        AddHealth(QStringLiteral("Weather"),
                  ViewState(oWeatherFreshness, oSettings.nWeatherStaleSeconds, m_oNow));
    }

    const SFreshness oDwdFreshness = m_oMirrorState.GetWarningsFreshness(EWarningSource::eDwd);
    if (HasReported(oDwdFreshness))
    {
        AddHealth(QStringLiteral("DWD"), ViewState(oDwdFreshness, oSettings.nWarningsStaleSeconds, m_oNow));
    }

    const SFreshness& oClimateFreshness = m_oMirrorState.GetClimateFreshness();
    if (HasReported(oClimateFreshness))
    {
        AddHealth(QStringLiteral("Sensors"),
                  ViewState(oClimateFreshness, oSettings.nClimateStaleSeconds, m_oNow));
    }

    // SoC temperature: colour by threshold. A throttle bit, once latched, is
    // proof of a past problem even if the temperature looks fine now.
    const std::optional<SPiHealth>& oPiHealth = m_oMirrorState.GetPiHealth();
    if (oPiHealth)
    {
        oView.fSocTemperatureC = oPiHealth->fSocTemperatureC;
        oView.fSocMaxTodayC = oPiHealth->fSocMaxTodayC;
        if (oPiHealth->nThrottledFlags != 0 || oPiHealth->fSocTemperatureC >= oSettings.fSocCriticalC)
        {
            oView.nSocLevel = 2;
        }
        else if (oPiHealth->fSocTemperatureC >= oSettings.fSocWarnC)
        {
            oView.nSocLevel = 1;
        }
    }
    const SFreshness& oPiHealthFreshness = m_oMirrorState.GetPiHealthFreshness();
    oView.nPiHealthState = ViewState(oPiHealthFreshness, oSettings.nPiHealthStaleSeconds, m_oNow);
    oView.sPiHealthError = ViewError(oPiHealthFreshness);

    if (!(oView == m_oStatus))
    {
        m_oStatus = oView;
        emit statusChanged();
    }
}

void CMirrorAdapter::RefreshClimate()
{
    const SPresentationSettings& oSettings = m_oMirrorState.GetSettings();
    SClimateView oView;

    if (const std::optional<SClimateReading>& oReading = m_oMirrorState.GetClimate())
    {
        oView.fTemperatureC = oReading->fTemperatureC;
        oView.fHumidityPercent = oReading->fHumidityPercent;
    }
    const SFreshness& oFreshness = m_oMirrorState.GetClimateFreshness();
    oView.nState = ViewState(oFreshness, oSettings.nClimateStaleSeconds, m_oNow);
    oView.sError = ViewError(oFreshness);

    if (!(oView == m_oClimate))
    {
        m_oClimate = oView;
        emit climateChanged();
    }
}

void CMirrorAdapter::RefreshWeather()
{
    const SPresentationSettings& oSettings = m_oMirrorState.GetSettings();
    SWeatherView oView;
    QList<CForecastModel::SRow> lForecast;

    const SFreshness& oFreshness = m_oMirrorState.GetWeatherFreshness();
    oView.nState = ViewState(oFreshness, oSettings.nWeatherStaleSeconds, m_oNow);
    oView.sError = ViewError(oFreshness);

    if (const std::optional<SWeather>& oWeather = m_oMirrorState.GetWeather())
    {
        const SCurrentWeather& oCurrent = oWeather->oCurrent;
        oView.fTemperatureC = oCurrent.fTemperatureC;
        oView.fHumidityPercent = oCurrent.fHumidityPercent;
        oView.nWeatherCode = oCurrent.nWeatherCode;
        oView.bIsDay = oCurrent.bIsDay;
        oView.bWindy = oCurrent.fWindGustsKmh && *oCurrent.fWindGustsKmh >= oSettings.fWindyGustKmh;

        // Today's max / min, and whichever sun event comes next.
        const QDate oToday = m_oNow.toLocalTime().date();
        for (const SDailyForecast& oDay : oWeather->lDaily)
        {
            if (oDay.oDate == oToday)
            {
                oView.fTodayMaxC = oDay.fMaxC;
                oView.fTodayMinC = oDay.fMinC;
            }
            for (const QDateTime& oEvent : { oDay.oSunrise, oDay.oSunset })
            {
                if (oEvent.isValid() && oEvent > m_oNow
                    && (!oView.oNextSunEvent.isValid() || oEvent < oView.oNextSunEvent))
                {
                    oView.oNextSunEvent = oEvent;
                    oView.bNextSunEventIsSunset = (oEvent == oDay.oSunset);
                }
            }
        }

        // Seven columns, 2 h apart, from the next even local hour: 07:42 ->
        // 08, 10, ... 20. An hour the forecast doesn't contain is left out
        // rather than drawn empty.
        QDateTime oStart = m_oNow.toLocalTime();
        oStart.setTime(QTime(oStart.time().hour(), 0));
        oStart = oStart.addSecs(3600);
        if (oStart.time().hour() % 2 != 0)
        {
            oStart = oStart.addSecs(3600);
        }
        for (int nColumn = 0; nColumn < 7; ++nColumn)
        {
            const QDateTime oSlot = oStart.addSecs(nColumn * 2 * 3600);
            for (const SHourlyForecast& oHour : oWeather->lHourly)
            {
                if (oHour.oTime == oSlot)
                {
                    lForecast.append({ oSlot.time().hour(), oHour.nWeatherCode, oHour.bIsDay,
                                       oHour.fTemperatureC, oHour.nPrecipitationProbability });
                    break;
                }
            }
        }
    }

    m_oForecastModel.SetRows(lForecast);

    if (!(oView == m_oWeather))
    {
        m_oWeather = oView;
        emit weatherChanged();
    }
}

void CMirrorAdapter::RefreshTransit()
{
    const SPresentationSettings& oSettings = m_oMirrorState.GetSettings();
    m_oStopModel.Update(m_oMirrorState, m_oNow);

    STransitView oView;
    int nBestSlack = 0;

    for (const CStopModel::SRow& oStop : m_oStopModel.GetRows())
    {
        if (oStop.oFreshness.oLastSuccess.isValid())
        {
            oView.bHasData = true;
        }

        // Next Best: of the visible rows, the departure you can still catch
        // without hurrying that has you leave soonest (PLAN.md §4, "The UI
        // inside the app"). Cancelled ones obviously don't count.
        const QList<CDepartureModel::SRow>& lRows = oStop.pDepartures->GetRows();
        const qsizetype nVisible = qMin<qsizetype>(lRows.size(), oSettings.nRowsPerStop);
        for (qsizetype nIndex = 0; nIndex < nVisible; ++nIndex)
        {
            const CDepartureModel::SRow& oRow = lRows.at(nIndex);
            if (oRow.oDeparture.bCancelled || oRow.oReachability.bHurry)
            {
                continue;
            }
            const int nSlack = oRow.oReachability.nSlackSeconds;
            if (!oView.bNextBestValid || nSlack < nBestSlack)
            {
                oView.bNextBestValid = true;
                nBestSlack = nSlack;
                oView.sNextBestLine = oRow.oDeparture.sLine;
                oView.sNextBestProduct = ProductName(oRow.oDeparture.eProduct);
                oView.sNextBestDirection = oRow.oDeparture.sDirection;
                oView.nNextBestLeaveMinutes = nSlack / 60;
            }
        }
    }

    if (!(oView == m_oTransit))
    {
        m_oTransit = oView;
        emit transitChanged();
    }
}

void CMirrorAdapter::RefreshWarnings()
{
    m_oWarningsModel.Update(m_oMirrorState, m_oNow);
}
