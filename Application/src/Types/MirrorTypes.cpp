#include "MirrorTypes.h"
#include <QJsonObject>

    const QString KEY_HURRY_SECONDS = QStringLiteral("hurrySeconds");
    const QString KEY_SOC_WARN_C = QStringLiteral("socWarnC");
    const QString KEY_SOC_CRITICAL_C = QStringLiteral("socCriticalC");
    const QString KEY_WINDY_GUST_KMH = QStringLiteral("windyGustKmh");
    const QString KEY_CLIMATE_STALE_SECONDS = QStringLiteral("climateStaleSeconds");
    const QString KEY_PI_HEALTH_STALE_SECONDS = QStringLiteral("piHealthStaleSeconds");
    const QString KEY_WEATHER_STALE_SECONDS = QStringLiteral("weatherStaleSeconds");
    const QString KEY_TRANSIT_STALE_SECONDS = QStringLiteral("transitStaleSeconds");
    const QString KEY_WARNINGS_STALE_SECONDS = QStringLiteral("warningsStaleSeconds");


QJsonObject SPresentationSettings::ToJson() const 
{
    QJsonObject oJson;
    oJson.insert(KEY_HURRY_SECONDS, nHurrySeconds);
    oJson.insert(KEY_SOC_WARN_C, fSocWarnC);
    oJson.insert(KEY_SOC_CRITICAL_C, fSocCriticalC);
    oJson.insert(KEY_WINDY_GUST_KMH, fWindyGustKmh);
    oJson.insert(KEY_CLIMATE_STALE_SECONDS, nClimateStaleSeconds);
    oJson.insert(KEY_PI_HEALTH_STALE_SECONDS, nPiHealthStaleSeconds);
    oJson.insert(KEY_WEATHER_STALE_SECONDS, nWeatherStaleSeconds);
    oJson.insert(KEY_TRANSIT_STALE_SECONDS, nTransitStaleSeconds);
    oJson.insert(KEY_WARNINGS_STALE_SECONDS, nWarningsStaleSeconds);

    return oJson;
}

SPresentationSettings SPresentationSettings::FromJson(const QJsonObject &oJson) 
{
  SPresentationSettings oSettings;

  oSettings.nHurrySeconds = oJson.value(KEY_HURRY_SECONDS).toInt(oSettings.nHurrySeconds); 
  oSettings.fSocWarnC = oJson.value(KEY_SOC_WARN_C).toDouble(oSettings.fSocWarnC);
  oSettings.fSocCriticalC = oJson.value(KEY_SOC_CRITICAL_C).toDouble(oSettings.fSocCriticalC);
  oSettings.fWindyGustKmh = oJson.value(KEY_WINDY_GUST_KMH).toDouble(oSettings.fWindyGustKmh);
  oSettings.nClimateStaleSeconds = oJson.value(KEY_CLIMATE_STALE_SECONDS).toInt(oSettings.nClimateStaleSeconds);
  oSettings.nPiHealthStaleSeconds = oJson.value(KEY_PI_HEALTH_STALE_SECONDS).toInt(oSettings.nPiHealthStaleSeconds);
  oSettings.nWeatherStaleSeconds = oJson.value(KEY_WEATHER_STALE_SECONDS).toInt(oSettings.nWeatherStaleSeconds);
  oSettings.nTransitStaleSeconds = oJson.value(KEY_TRANSIT_STALE_SECONDS).toInt(oSettings.nTransitStaleSeconds);
  oSettings.nWarningsStaleSeconds = oJson.value(KEY_WARNINGS_STALE_SECONDS).toInt(oSettings.nWarningsStaleSeconds);

  return oSettings;
}

