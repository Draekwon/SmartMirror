#pragma once

#include "MirrorTypes.h"

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>

#include <optional>

/*!
    \brief The latest snapshot of everything the mirror shows, plus how fresh
           each part is (PLAN.md §4, "Why a central MirrorState").

    CMainController owns the one instance, writes, and consumers read:
     - CMainController calls the Set...() functions with what the providers
       delivered, or Set...Error() when they failed.
     - Consumers (the QML UI, later the web API) read through the Get...()
       functions and listen to the ...Changed() signals. They get a const
       reference and never write.

    Every Set...() stamps the domain's SFreshness with the current UTC time.
    A failure keeps the last good data: consumers show it as stale together
    with the error, rather than an empty screen (PLAN.md §4, data-flow rules).

    No timers and no I/O in here: the app owns the cadence, providers own the
    protocols. This class only remembers and notifies.
 */
class CMirrorState final : public QObject
{
    Q_OBJECT

public:
    explicit CMirrorState(QObject* parent = nullptr);

    // --- settings consumers need -------------------------------------------
    const SPresentationSettings& GetSettings() const;
    void SetSettings(const SPresentationSettings& oSettings);

    // --- presence ------------------------------------------------------------
    //! The single awake flag (PLAN.md §3). The UI fades out and stops every
    //! timer and animation while it is false. True until a presence source
    //! says otherwise.
    bool IsAwake() const;
    void SetAwake(bool bAwake);

    // --- destination mode ----------------------------------------------------
    //! "work", "friend", "home"; empty while none is resolved.
    const QString& GetDestinationMode() const;
    void SetDestinationMode(const QString& sMode);

    // --- indoor climate --------------------------------------------------------
    const std::optional<SClimateReading>& GetClimate() const;
    const SFreshness& GetClimateFreshness() const;
    void SetClimate(const SClimateReading& oReading);
    void SetClimateError(const QString& sMessage);

    // --- Pi health -------------------------------------------------------------
    const std::optional<SPiHealth>& GetPiHealth() const;
    const SFreshness& GetPiHealthFreshness() const;
    void SetPiHealth(const SPiHealth& oHealth);
    void SetPiHealthError(const QString& sMessage);

    // --- weather -------------------------------------------------------------
    const std::optional<SWeather>& GetWeather() const;
    const SFreshness& GetWeatherFreshness() const;
    void SetWeather(const SWeather& oWeather);
    void SetWeatherError(const QString& sMessage);

    // --- transit -------------------------------------------------------------
    //! The configured stops in config order, each with its latest departures.
    const QList<STransitStop>& GetTransitStops() const;
    //! Default-constructed (never succeeded, never failed) for an unknown key.
    SFreshness GetTransitFreshness(const QString& sStopKey) const;

    //! From config: replaces the list of stops. Departures and freshness of
    //! stops whose key stays are kept; the departures in lStops are ignored.
    void SetTransitStops(const QList<STransitStop>& lStops);
    //! Replaces one stop's departures. Ignored, with a warning, for a key that
    //! isn't configured.
    void SetDepartures(const QString& sStopKey, const QList<SDeparture>& lDepartures);
    void SetDeparturesError(const QString& sStopKey, const QString& sMessage);

    // --- warnings, one list per source ------------------------------------------
    QList<SWarning> GetWarnings(EWarningSource eSource) const;
    SFreshness GetWarningsFreshness(EWarningSource eSource) const;
    void SetWarnings(EWarningSource eSource, const QList<SWarning>& lWarnings);
    void SetWarningsError(EWarningSource eSource, const QString& sMessage);

signals:
    void SettingsChanged();
    void AwakeChanged(bool bAwake);
    void DestinationModeChanged();
    void ClimateChanged();
    void PiHealthChanged();
    void WeatherChanged();
    void TransitChanged();
    void WarningsChanged();

private:
    static void MarkSuccess(SFreshness& oFreshness);
    static void MarkError(SFreshness& oFreshness, const QString& sMessage);

    //! Index into m_lTransitStops, or -1.
    int FindStop(const QString& sStopKey) const;

private:
    SPresentationSettings m_oSettings;
    bool m_bAwake = true;
    QString m_sDestinationMode;

    std::optional<SClimateReading> m_oClimate;
    SFreshness m_oClimateFreshness;

    std::optional<SPiHealth> m_oPiHealth;
    SFreshness m_oPiHealthFreshness;

    std::optional<SWeather> m_oWeather;
    SFreshness m_oWeatherFreshness;

    QList<STransitStop> m_lTransitStops;
    QMap<QString, SFreshness> m_mTransitFreshness;      //!< by stop key

    QMap<EWarningSource, QList<SWarning>> m_mWarnings;
    QMap<EWarningSource, SFreshness> m_mWarningsFreshness;
};
