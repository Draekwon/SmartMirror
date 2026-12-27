#include "SettingTypes.h"
#include "TransitController.h"

#include <QJsonArray>


const QString KEY_LOCATION_LATITUDE = QStringLiteral("location_latitude");
const QString KEY_LOCATION_LONGITUDE = QStringLiteral("location_longitude");

const QString KEY_TRANSIT_STOP_LABEL = QStringLiteral("transit_stop_label");
const QString KEY_TRANSIT_PLATFORM_IDS = QStringLiteral("transit_platform_ids");
const QString KEY_TRANSIT_PRODUCT = QStringLiteral("transit_product");
const QString KEY_TRANSIT_WALK_MINUTES = QStringLiteral("transit_walk_minutes");


QJsonObject SettingTypes::SLocation::ToJson() const 
{ 
    QJsonObject oJson;

    oJson.insert(KEY_LOCATION_LATITUDE, fLatitude);
    oJson.insert(KEY_LOCATION_LONGITUDE, fLongitude);

    return oJson; 
}

SettingTypes::SLocation SettingTypes::SLocation::FromJson(const QJsonObject &oJson) 
{
    SettingTypes::SLocation oLocation;

    oLocation.fLatitude = oJson.value(KEY_LOCATION_LATITUDE).toDouble(oLocation.fLatitude);
    oLocation.fLongitude = oJson.value(KEY_LOCATION_LONGITUDE).toDouble(oLocation.fLongitude);
    
    return oLocation;
}


QJsonObject SettingTypes::STransitStop::ToJson() const 
{
    QJsonObject oJson;

    oJson.insert(KEY_TRANSIT_STOP_LABEL, sStopLabel);
    QJsonArray oPlatformIdsJsonArray;
    for (const auto& sPlatformId : aPlatformIds)
    {
        oPlatformIdsJsonArray.append(sPlatformId);
    }
    oJson.insert(KEY_TRANSIT_PLATFORM_IDS, oPlatformIdsJsonArray);
    oJson.insert(KEY_TRANSIT_PRODUCT, static_cast<int>(eProduct));
    oJson.insert(KEY_TRANSIT_WALK_MINUTES, nWalkMinutes);

    return oJson; 
}

SettingTypes::STransitStop SettingTypes::STransitStop::FromJson(const QJsonObject &oJson) 
{
    SettingTypes::STransitStop oTransitStop;

    oTransitStop.sStopLabel = oJson.value(KEY_TRANSIT_STOP_LABEL).toString(oTransitStop.sStopLabel);

    const auto oPlatformIdsJsonArray = oJson.value(KEY_TRANSIT_PLATFORM_IDS).toArray();
    if (!oPlatformIdsJsonArray.isEmpty())
    {
        oTransitStop.aPlatformIds.clear();
        for (const auto& oPlatformId : oPlatformIdsJsonArray)
        {
            oTransitStop.aPlatformIds.append(oPlatformId.toString());
        }
    }

    oTransitStop.eProduct = static_cast<CTransitController::EProduct>(oJson.value(KEY_TRANSIT_PRODUCT).toInt(static_cast<int>(oTransitStop.eProduct)));
    oTransitStop.nWalkMinutes = oJson.value(KEY_TRANSIT_WALK_MINUTES).toInt(oTransitStop.nWalkMinutes);

    return oTransitStop;
}