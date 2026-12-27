#include "TransitController.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrlQuery>

static constexpr int TRANSFER_TIMEOUT_MS = 10'000;

static const QString STOPTIMES_URL = QStringLiteral("https://api.transitous.org/api/v6/stoptimes");


// A missing value gives an invalid date/time.
static QDateTime ToTime(const QJsonValue& oValue)
{
    return QDateTime::fromString(oValue.toString(), Qt::ISODate).toUTC();
}


CTransitController::CTransitController(const QString& sUserAgent, QObject* parent)
    : QObject(parent)
    , m_oNetworkManager(this)
    , m_sUserAgent(sUserAgent)
{
    m_oNetworkManager.setTransferTimeout(TRANSFER_TIMEOUT_MS);
    m_oNetworkManager.setAutoDeleteReplies(true);
}

void CTransitController::FetchDepartures(const QString& sStopKey, const QStringList& aPlatformIds)
{
    // Any platform id returns the whole stop. n is a minimum, window is in seconds,
    // the larger result wins. An empty list is rejected by the server.
    QUrlQuery oQuery;
    oQuery.addQueryItem("stopId", aPlatformIds.value(0));
    oQuery.addQueryItem("n", "10");
    oQuery.addQueryItem("window", "3600");
    oQuery.addQueryItem("withAlerts", "false");

    QUrl oUrl(STOPTIMES_URL);
    oUrl.setQuery(oQuery);
    QNetworkRequest oRequest(oUrl);
    oRequest.setHeader(QNetworkRequest::UserAgentHeader, m_sUserAgent);

    QNetworkReply* pReply = m_oNetworkManager.get(oRequest);
    connect(pReply, &QNetworkReply::finished, this, [this, pReply, sStopKey, aPlatformIds]()
    {
        OnReplyFinished(pReply, sStopKey, aPlatformIds);
    });
}

void CTransitController::OnReplyFinished(QNetworkReply* pReply, const QString& sStopKey, const QStringList& aPlatformIds)
{
    const QJsonObject oJson = QJsonDocument::fromJson(pReply->readAll()).object();

    if (pReply->error() != QNetworkReply::NoError)
    {
        emit ErrorOccurred(sStopKey, oJson["error"].toString(pReply->errorString()));
        return;
    }
    if (oJson.isEmpty())
    {
        emit ErrorOccurred(sStopKey, QStringLiteral("Transit reply is not a JSON object"));
        return;
    }

    QList<SDeparture> aDepartures;
    const QJsonArray aStopTimes = oJson["stopTimes"].toArray();
    for (const QJsonValue& oStopTime : aStopTimes)
    {
        // The reply has all platforms of the stop, so this picks the directions
        if (aPlatformIds.contains(oStopTime["place"]["stopId"].toString()))
        {
            aDepartures.append(ParseDeparture(oStopTime.toObject()));
        }
    }

    emit NewDepartures(sStopKey, aDepartures);
}

CTransitController::SDeparture CTransitController::ParseDeparture(const QJsonObject& oJson)
{
    static const QHash<QString, EProduct> PRODUCTS = {
        {"SUBURBAN", EProduct::eSuburban},
        {"SUBWAY", EProduct::eSubway},
        {"TRAM", EProduct::eTram},
        {"BUS", EProduct::eBus},
        {"FERRY", EProduct::eFerry},
        {"REGIONAL_RAIL", EProduct::eRegional},
        {"HIGHSPEED_RAIL", EProduct::eExpress},
        {"LONG_DISTANCE", EProduct::eExpress}
    };

    const QJsonValue oPlace = oJson["place"];

    SDeparture oDeparture;
    oDeparture.sTripId = oJson["tripId"].toString();
    oDeparture.sLine = oJson["displayName"].toString();
    oDeparture.eProduct = PRODUCTS.value(oJson["mode"].toString(), EProduct::eUnknown);
    oDeparture.sDirection = oJson["headsign"].toString();
    oDeparture.sPlatformId = oPlace["stopId"].toString();
    oDeparture.sPlatform = oPlace["track"].toString();
    oDeparture.oPlannedWhen = ToTime(oPlace["scheduledDeparture"]);
    oDeparture.bCancelled = oJson["cancelled"].toBool();

    // Without realtime data "departure" is only the planned time again
    if (oJson["realTime"].toBool() && !oDeparture.bCancelled)
    {
        oDeparture.oWhen = ToTime(oPlace["departure"]);
    }

    return oDeparture;
}
