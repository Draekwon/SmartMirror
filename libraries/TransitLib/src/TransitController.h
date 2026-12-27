#pragma once

#include <QDateTime>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>

class QNetworkReply;


/*!
    \brief Fetches the next departures of a stop from Transitous (MOTIS).
        --> https://transitous.org/api/
 */
class CTransitController final : public QObject
{
    Q_OBJECT
public:

    enum class EProduct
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
        QString sTripId;                                //!< stable for the same trip across fetches
        QString sLine;                                  //!< "U7"
        EProduct eProduct = EProduct::eUnknown;
        QString sDirection;                             //!< headsign
        QString sPlatformId;                            //!< the matching id from aPlatformIds
        QString sPlatform;                              //!< track to show, empty if not delivered (most buses)
        QDateTime oPlannedWhen;                         //!< UTC
        QDateTime oWhen;                                //!< UTC, realtime; invalid without realtime data or when cancelled
        bool bCancelled = false;
    };


public:
    //! \param sUserAgent Transitous requires app name, version and a contact in every request
    explicit CTransitController(const QString& sUserAgent, QObject* parent = nullptr);

    //! Request the departures of one stop. The result arrives in NewDepartures, or ErrorOccurred.
    //! \param sStopKey Any name for the stop, comes back unchanged in the signals.
    //! \param aPlatformIds Platforms of one and the same stop, usually one per direction.
    void FetchDepartures(const QString& sStopKey, const QStringList& aPlatformIds);

signals:

    void NewDepartures(const QString& sStopKey, const QList<CTransitController::SDeparture>& aDepartures);
    void ErrorOccurred(const QString& sStopKey, const QString& sErrorMessage);

private: // Member functions

    void OnReplyFinished(QNetworkReply* pReply, const QString& sStopKey, const QStringList& aPlatformIds);

private: // Member variables

    QNetworkAccessManager m_oNetworkManager;
    QString m_sUserAgent;

private: // Static member functions

    static SDeparture ParseDeparture(const QJsonObject& oJson);

};
