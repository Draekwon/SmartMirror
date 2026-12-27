#include "WeatherController.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QTimeZone>

static constexpr int TRANSFER_TIMEOUT_MS = 10'000;

// %1 = latitude, %2 = longitude
static const QString FORECAST_URL = QStringLiteral(
    "https://api.open-meteo.com/v1/forecast?latitude=%1&longitude=%2"
    "&current=temperature_2m,relative_humidity_2m,weather_code,wind_gusts_10m,is_day"
    "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
    "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset"
    "&timezone=auto&timeformat=unixtime&forecast_days=2&forecast_hours=24");


// A JSON null or a missing value must stay empty, not become 0.
static std::optional<double> ToDouble(const QJsonValue& oValue)
{
    return oValue.isDouble() ? std::optional(oValue.toDouble()) : std::nullopt;
}

static std::optional<int> ToInt(const QJsonValue& oValue)
{
    return oValue.isDouble() ? std::optional(oValue.toInt()) : std::nullopt;
}

static QDateTime ToTime(const QJsonValue& oValue)
{
    return oValue.isDouble() ? QDateTime::fromSecsSinceEpoch(oValue.toInteger(), QTimeZone::UTC)
                             : QDateTime();
}


CWeatherController::CWeatherController(QObject* parent)
    : QObject(parent)
    , m_oNetworkManager(this)
{
    m_oNetworkManager.setTransferTimeout(TRANSFER_TIMEOUT_MS);
    m_oNetworkManager.setAutoDeleteReplies(true);
    connect(&m_oNetworkManager, &QNetworkAccessManager::finished,
            this, &CWeatherController::OnReplyFinished);
}

void CWeatherController::FetchWeather(double fLatitude, double fLongitude)
{
    const QString sUrl = FORECAST_URL.arg(fLatitude, 0, 'f', 4)
                                     .arg(fLongitude, 0, 'f', 4);
    m_oNetworkManager.get(QNetworkRequest(QUrl(sUrl)));
}

void CWeatherController::OnReplyFinished(QNetworkReply* pReply)
{
    const QJsonObject oJson = QJsonDocument::fromJson(pReply->readAll()).object();

    if (pReply->error() != QNetworkReply::NoError)
    {
        // Open-Meteo explains a rejected request in "reason"
        emit ErrorOccurred(oJson["reason"].toString(pReply->errorString()));
        return;
    }
    if (oJson.isEmpty())
    {
        emit ErrorOccurred(QStringLiteral("Weather reply is not a JSON object"));
        return;
    }

    emit NewWeather(ParseWeather(oJson));
}

CWeatherController::SWeatherData CWeatherController::ParseWeather(const QJsonObject& oJson)
{
    SWeatherData oWeather;

    const QJsonValue oCurrent = oJson["current"];
    oWeather.oCurrent.fTemperatureC = ToDouble(oCurrent["temperature_2m"]);
    oWeather.oCurrent.fHumidityPercent = ToDouble(oCurrent["relative_humidity_2m"]);
    oWeather.oCurrent.nWeatherCode = ToInt(oCurrent["weather_code"]);
    oWeather.oCurrent.fWindGustsKmh = ToDouble(oCurrent["wind_gusts_10m"]);
    oWeather.oCurrent.bIsDay = oCurrent["is_day"].toInt(1) != 0;

    // "hourly" and "daily" hold one array per variable, all indexed like "time"
    const QJsonValue oHourly = oJson["hourly"];
    for (qsizetype i = 0; i < oHourly["time"].toArray().size(); ++i)
    {
        SHour oHour;
        oHour.oTime = ToTime(oHourly["time"][i]);
        oHour.fTemperatureC = ToDouble(oHourly["temperature_2m"][i]);
        oHour.nWeatherCode = ToInt(oHourly["weather_code"][i]);
        oHour.nPrecipitationProbability = ToInt(oHourly["precipitation_probability"][i]);
        oHour.bIsDay = oHourly["is_day"][i].toInt(1) != 0;
        oWeather.aHourly.append(oHour);
    }

    // Open-Meteo uses one fixed UTC offset for the whole reply, also across a clock
    // change, so the date must come from that offset and not from a time zone.
    const int nUtcOffsetSeconds = oJson["utc_offset_seconds"].toInt();
    const QJsonValue oDaily = oJson["daily"];
    for (qsizetype i = 0; i < oDaily["time"].toArray().size(); ++i)
    {
        SDay oDay;
        oDay.oDate = ToTime(oDaily["time"][i]).addSecs(nUtcOffsetSeconds).date();
        oDay.fMaxC = ToDouble(oDaily["temperature_2m_max"][i]);
        oDay.fMinC = ToDouble(oDaily["temperature_2m_min"][i]);
        oDay.oSunrise = ToTime(oDaily["sunrise"][i]);
        oDay.oSunset = ToTime(oDaily["sunset"][i]);
        oWeather.aDaily.append(oDay);
    }

    return oWeather;
}
