#pragma once

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

// ---------------------------------------------------------------------------
// MirrorTypes: the app's plain data -- what CMainController writes into
// MirrorState and what the consumers read (PLAN.md §4). Structs only: no
// logic, no QObject, no I/O, so a test can build them by hand.
//
// Part of the app, not of a library: the provider libraries don't know these
// types. They deliver their own results (ClimateSensorLib emits two doubles),
// and CMainController converts them into the structs below.
//
// Conventions:
//  - Times are UTC QDateTimes. Europe/Berlin is a display concern.
//  - A value the source didn't deliver is std::nullopt or an invalid
//    QDateTime, never a made-up 0. Consumers show nothing for it.
// ---------------------------------------------------------------------------


//! When a domain last succeeded and last failed. CMirrorState stamps these on
//! every Set...() call; nobody fills them in by hand.
struct SFreshness
{
    QDateTime oLastSuccess;     //!< Invalid: no data has arrived yet.
    QDateTime oLastError;       //!< Invalid: nothing has failed yet.
    QString sLastError;         //!< Message of the most recent failure.
};


// --- indoor climate: ClimateSensorLib (SHT31) --------------------------------

struct SClimateReading
{
    double fTemperatureC = 0.0;
    double fHumidityPercent = 0.0;
};


// --- Pi health: PiHealthLib (sysfs) -------------------------------------------

struct SPiHealth
{
    double fSocTemperatureC = 0.0;
    //! Highest reading since local midnight -- the number that says whether
    //! the enclosure works.
    double fSocMaxTodayC = 0.0;
    //! get_throttled bitmask. 0 is healthy; the upper bits latch past events.
    quint32 nThrottledFlags = 0;
};


// --- weather: WeatherLib (Open-Meteo) -----------------------------------------

struct SCurrentWeather
{
    std::optional<double> fTemperatureC;
    std::optional<double> fHumidityPercent;
    std::optional<int> nWeatherCode;            //!< WMO code
    std::optional<double> fWindGustsKmh;
    bool bIsDay = true;
};

struct SHourlyForecast
{
    QDateTime oTime;                            //!< start of the hour
    std::optional<double> fTemperatureC;
    std::optional<int> nWeatherCode;
    std::optional<int> nPrecipitationProbability;   //!< percent
    bool bIsDay = true;
};

struct SDailyForecast
{
    QDate oDate;                                //!< local date
    std::optional<double> fMaxC;
    std::optional<double> fMinC;
    QDateTime oSunrise;                         //!< invalid if not delivered
    QDateTime oSunset;
};

struct SWeather
{
    SCurrentWeather oCurrent;
    QList<SHourlyForecast> aHourly;             //!< ascending, from the current hour on
    QList<SDailyForecast> aDaily;               //!< ascending, starting today
};


// --- transit: TransitLib (Transitous) -----------------------------------------

//! What runs there, for badge colours and stop pictograms.
enum class ETransitProduct
{
    eUnknown,
    eSuburban,
    eSubway,
    eTram,
    eBus,
    eFerry,
    eExpress,
    eRegional
};

struct SDeparture
{
    //! Stable for the same trip across fetches. Lets a consumer tell "same
    //! departure, new time" from "a different departure". May be empty.
    QString sTripId;
    QString sLine;                              //!< "M29", "U7"
    ETransitProduct eProduct = ETransitProduct::eUnknown;
    QString sDirection;                         //!< headsign
    QString sPlatformId;                        //!< tells the directions of a stop apart
    QString sPlatform;                          //!< track to show, empty if unknown
    QDateTime oPlannedWhen;
    //! Realtime. Invalid when there is no realtime data -- or the departure is
    //! cancelled -- in which case consumers fall back to oPlannedWhen.
    QDateTime oWhen;
    bool bCancelled = false;
};

//! One configured stop: the fixed part from config, the departures from the
//! provider.
struct STransitStop
{
    QString sKey;                               //!< config key, e.g. "bus_a"
    QString sLabel;                             //!< "Hauptstr."
    //! For the stop's pictogram. eUnknown draws none.
    ETransitProduct eProduct = ETransitProduct::eUnknown;
    int nWalkSeconds = 0;
    //! Already narrowed to the configured platforms, i.e. the wanted directions.
    //! Any order; consumers sort and drop what can't be reached any more.
    QList<SDeparture> aDepartures;
};


// --- warnings: WarningsLib (DWD), transit, the mirror itself ------------------

enum class EWarningSource
{
    eDwd,
    eTransit,
    eMirror
};

enum class EWarningSeverity
{
    eInfo,
    eWarning,
    eCritical
};

struct SWarning
{
    EWarningSource eSource = EWarningSource::eDwd;
    EWarningSeverity eSeverity = EWarningSeverity::eInfo;
    QString sSubject;                           //!< "U7", a district; may be empty
    QString sText;
    QDateTime oEnd;                             //!< invalid if open-ended
};


// --- what consumers need from config ------------------------------------------

//! Numbers both consumers must agree on, so they live in MirrorState rather
//! than in each consumer (PLAN.md §4). The app fills them from
//! settings.json (CSettingsHandler); the defaults below apply for missing keys.
struct SPresentationSettings
{
    //! A departure with less slack than this, after walking, is "hurry".
    int nHurrySeconds = 120;

    double fSocWarnC = 70.0;
    double fSocCriticalC = 78.0;
    //! Gusts at or above this show as "Windy" instead of the WMO condition.
    double fWindyGustKmh = 50.0;

    //! Data older than this counts as stale. Two or more missed polls.
    int nClimateStaleSeconds = 5 * 60;         // polled every min
    int nPiHealthStaleSeconds = 60;             // every 15 s
    int nWeatherStaleSeconds = 45 * 60;         // every 15 min
    int nTransitStaleSeconds = 2 * 60;          // every 60 s
    int nWarningsStaleSeconds = 30 * 60;        // every 10 min

    QJsonObject ToJson() const;
    static SPresentationSettings FromJson(const QJsonObject& oJson);
    bool operator==(const SPresentationSettings& oOther) const = default;
};
