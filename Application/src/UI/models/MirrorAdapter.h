#pragma once

#include "ForecastModel.h"
#include "StopModel.h"
#include "WarningsModel.h"

#include <QAbstractItemModel>
#include <QDateTime>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <optional>

class CMirrorState;

/*!
    \brief MirrorState as the QML sees it: one property per thing on screen,
           with change signals QML bindings can follow.

    The adapter of PLAN.md §4. MirrorState holds raw facts (°C, WMO codes,
    absolute departure times, freshness timestamps); this class turns them,
    plus the current time, into what each area shows:

     - Missing data is NaN for numbers, -1 for codes and counts, an empty
       string or an invalid date otherwise. The QML shows nothing for it.
     - Every area gets a view state (0 ok, 1 stale, 2 failing) and an error
       message (empty when the last attempt succeeded). The QML shows the
       error instead of the data when there is none, and next to it when
       there is last-good data.

    It only reads MirrorState. Tick() is called once a second by
    CUiController, only while awake; everything that moves with time is
    recomputed there. Each group of properties emits its signal only when one
    of its values actually changed.
 */
class CMirrorAdapter final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(MirrorAdapter)
    QML_UNCREATABLE("Created by CUiController and passed to Main.qml as a required property.")

    // --- clock, presence, destination mode
    Q_PROPERTY(QDateTime now READ now NOTIFY nowChanged)
    Q_PROPERTY(bool awake READ awake NOTIFY awakeChanged)
    Q_PROPERTY(QString modeLabel READ modeLabel NOTIFY modeLabelChanged)

    // --- status bar
    //! [{ label, state }] for each domain that has reported anything.
    Q_PROPERTY(QVariantList health READ health NOTIFY statusChanged)
    //! Age of the oldest stop's last success; -1 without any.
    Q_PROPERTY(int transitAgeSeconds READ transitAgeSeconds NOTIFY statusChanged)
    //! That age is past the stale threshold. Separate from transitState,
    //! which is also 2 when a fetch just failed but the data is seconds old.
    Q_PROPERTY(bool transitStale READ transitStale NOTIFY statusChanged)
    Q_PROPERTY(int transitState READ transitState NOTIFY statusChanged)
    Q_PROPERTY(double socTemperature READ socTemperature NOTIFY statusChanged)
    Q_PROPERTY(double socMaxToday READ socMaxToday NOTIFY statusChanged)
    //! 0 normal, 1 above warnC, 2 above criticalC or throttling ever latched.
    Q_PROPERTY(int socLevel READ socLevel NOTIFY statusChanged)
    Q_PROPERTY(int piHealthState READ piHealthState NOTIFY statusChanged)
    Q_PROPERTY(QString piHealthError READ piHealthError NOTIFY statusChanged)

    // --- climate strip, inside
    Q_PROPERTY(double insideTemperature READ insideTemperature NOTIFY climateChanged)
    Q_PROPERTY(double insideHumidity READ insideHumidity NOTIFY climateChanged)
    Q_PROPERTY(int insideState READ insideState NOTIFY climateChanged)
    Q_PROPERTY(QString insideError READ insideError NOTIFY climateChanged)

    // --- climate strip, outside + forecast strip
    Q_PROPERTY(double outsideTemperature READ outsideTemperature NOTIFY weatherChanged)
    Q_PROPERTY(double outsideHumidity READ outsideHumidity NOTIFY weatherChanged)
    Q_PROPERTY(int weatherCode READ weatherCode NOTIFY weatherChanged)
    Q_PROPERTY(bool isDay READ isDay NOTIFY weatherChanged)
    Q_PROPERTY(bool windy READ windy NOTIFY weatherChanged)
    Q_PROPERTY(double todayMax READ todayMax NOTIFY weatherChanged)
    Q_PROPERTY(double todayMin READ todayMin NOTIFY weatherChanged)
    //! The next sunrise or sunset, whichever comes first. Invalid without data.
    Q_PROPERTY(QDateTime nextSunEvent READ nextSunEvent NOTIFY weatherChanged)
    Q_PROPERTY(bool nextSunEventIsSunset READ nextSunEventIsSunset NOTIFY weatherChanged)
    Q_PROPERTY(int weatherState READ weatherState NOTIFY weatherChanged)
    Q_PROPERTY(QString weatherError READ weatherError NOTIFY weatherChanged)
    Q_PROPERTY(QAbstractItemModel* forecast READ forecast CONSTANT)

    // --- Next Best bar + departure board
    //! At least one stop has delivered departures at some point.
    Q_PROPERTY(bool hasTransit READ hasTransit NOTIFY transitChanged)
    Q_PROPERTY(bool nextBestValid READ nextBestValid NOTIFY transitChanged)
    Q_PROPERTY(QString nextBestLine READ nextBestLine NOTIFY transitChanged)
    Q_PROPERTY(QString nextBestProduct READ nextBestProduct NOTIFY transitChanged)
    Q_PROPERTY(QString nextBestDirection READ nextBestDirection NOTIFY transitChanged)
    Q_PROPERTY(int nextBestLeaveMinutes READ nextBestLeaveMinutes NOTIFY transitChanged)
    Q_PROPERTY(QAbstractItemModel* stops READ stops CONSTANT)

    // --- warnings region
    Q_PROPERTY(QAbstractItemModel* warnings READ warnings CONSTANT)

public:
    explicit CMirrorAdapter(const CMirrorState& oMirrorState, QObject* parent = nullptr);

    //! The 1 Hz tick: recomputes everything that depends on the time.
    void Tick(const QDateTime& oNowUtc);

    //! Space on a desktop keyboard. The UI only reads MirrorState, so it
    //! asks; whoever owns MirrorState decides (main.cpp, later the presence
    //! state machine).
    Q_INVOKABLE void requestAwakeToggle();

    // Property getters, named like the properties.
    QDateTime now() const { return m_oNow; }
    bool awake() const;
    QString modeLabel() const { return m_sModeLabel; }

    QVariantList health() const { return m_oStatus.lHealth; }
    int transitAgeSeconds() const { return m_oStatus.nTransitAgeSeconds; }
    bool transitStale() const { return m_oStatus.bTransitStale; }
    int transitState() const { return m_oStatus.nTransitState; }
    double socTemperature() const { return OrNaN(m_oStatus.fSocTemperatureC); }
    double socMaxToday() const { return OrNaN(m_oStatus.fSocMaxTodayC); }
    int socLevel() const { return m_oStatus.nSocLevel; }
    int piHealthState() const { return m_oStatus.nPiHealthState; }
    QString piHealthError() const { return m_oStatus.sPiHealthError; }

    double insideTemperature() const { return OrNaN(m_oClimate.fTemperatureC); }
    double insideHumidity() const { return OrNaN(m_oClimate.fHumidityPercent); }
    int insideState() const { return m_oClimate.nState; }
    QString insideError() const { return m_oClimate.sError; }

    double outsideTemperature() const { return OrNaN(m_oWeather.fTemperatureC); }
    double outsideHumidity() const { return OrNaN(m_oWeather.fHumidityPercent); }
    int weatherCode() const { return m_oWeather.nWeatherCode.value_or(-1); }
    bool isDay() const { return m_oWeather.bIsDay; }
    bool windy() const { return m_oWeather.bWindy; }
    double todayMax() const { return OrNaN(m_oWeather.fTodayMaxC); }
    double todayMin() const { return OrNaN(m_oWeather.fTodayMinC); }
    QDateTime nextSunEvent() const { return m_oWeather.oNextSunEvent; }
    bool nextSunEventIsSunset() const { return m_oWeather.bNextSunEventIsSunset; }
    int weatherState() const { return m_oWeather.nState; }
    QString weatherError() const { return m_oWeather.sError; }
    QAbstractItemModel* forecast() { return &m_oForecastModel; }

    bool hasTransit() const { return m_oTransit.bHasData; }
    bool nextBestValid() const { return m_oTransit.bNextBestValid; }
    QString nextBestLine() const { return m_oTransit.sNextBestLine; }
    QString nextBestProduct() const { return m_oTransit.sNextBestProduct; }
    QString nextBestDirection() const { return m_oTransit.sNextBestDirection; }
    int nextBestLeaveMinutes() const { return m_oTransit.nNextBestLeaveMinutes; }
    QAbstractItemModel* stops() { return &m_oStopModel; }

    QAbstractItemModel* warnings() { return &m_oWarningsModel; }

signals:
    void nowChanged();
    void awakeChanged();
    void modeLabelChanged();
    void statusChanged();
    void climateChanged();
    void weatherChanged();
    void transitChanged();
    void awakeToggleRequested();

private:
    // What each group of properties shows. Compared before emitting, so a
    // tick that changes nothing re-evaluates no bindings. std::optional
    // rather than NaN inside, because NaN != NaN would make every comparison
    // "changed".
    struct SStatusView
    {
        QVariantList lHealth;
        int nTransitAgeSeconds = -1;
        bool bTransitStale = false;
        int nTransitState = 0;
        std::optional<double> fSocTemperatureC;
        std::optional<double> fSocMaxTodayC;
        int nSocLevel = 0;
        int nPiHealthState = 0;
        QString sPiHealthError;
        bool operator==(const SStatusView&) const = default;
    };

    struct SClimateView
    {
        std::optional<double> fTemperatureC;
        std::optional<double> fHumidityPercent;
        int nState = 0;
        QString sError;
        bool operator==(const SClimateView&) const = default;
    };

    struct SWeatherView
    {
        std::optional<double> fTemperatureC;
        std::optional<double> fHumidityPercent;
        std::optional<int> nWeatherCode;
        bool bIsDay = true;
        bool bWindy = false;
        std::optional<double> fTodayMaxC;
        std::optional<double> fTodayMinC;
        QDateTime oNextSunEvent;
        bool bNextSunEventIsSunset = false;
        int nState = 0;
        QString sError;
        bool operator==(const SWeatherView&) const = default;
    };

    struct STransitView
    {
        bool bHasData = false;
        bool bNextBestValid = false;
        QString sNextBestLine;
        QString sNextBestProduct;
        QString sNextBestDirection;
        int nNextBestLeaveMinutes = 0;
        bool operator==(const STransitView&) const = default;
    };

private:
    static double OrNaN(const std::optional<double>& oValue);

    void RefreshAll();
    void RefreshMode();
    void RefreshStatus();
    void RefreshClimate();
    void RefreshWeather();
    void RefreshTransit();
    void RefreshWarnings();

private:
    const CMirrorState& m_oMirrorState;
    QDateTime m_oNow;

    QString m_sModeLabel;
    SStatusView m_oStatus;
    SClimateView m_oClimate;
    SWeatherView m_oWeather;
    STransitView m_oTransit;

    CForecastModel m_oForecastModel;
    CStopModel m_oStopModel;
    CWarningsModel m_oWarningsModel;
};
