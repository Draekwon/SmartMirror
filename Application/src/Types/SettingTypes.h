#pragma once

#include <QJsonObject>
#include "TransitController.h"

namespace SettingTypes
{



struct SLocation
{
    // default location is Berlin, Germany
    double fLatitude = 52.52;
    double fLongitude = 13.40;

    QJsonObject ToJson() const;
    static SLocation FromJson(const QJsonObject& oJson);

    bool operator==(const SLocation& oOther) const = default;
};


struct STransitStop
{
    QString sStopLabel = QStringLiteral("S+U Alexanderplatz");  //!< label of the stop, e.g. "S+U Alexanderplatz"
    QStringList aPlatformIds = {"de-VBB_de:11000:900100003::3", "de-VBB_de:11000:900100003::4"};                   //!< platform ids of the stop
    CTransitController::EProduct eProduct = CTransitController::EProduct::eSubway;   
    int nWalkMinutes = 0; 

    QJsonObject ToJson() const;
    static STransitStop FromJson(const QJsonObject& oJson);

    bool operator==(const STransitStop& oOther) const = default;

};


} // namespace SettingTypes