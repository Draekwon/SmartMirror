#pragma once

#include <QDateTime>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <optional>

class QNetworkReply;


/*!
    \brief Fetches the weather from Open-Meteo.
        --> https://open-meteo.com/en/docs
 */
class CWeatherController final : public QObject
{
    Q_OBJECT
public:

    // The structs are nested so their names can't clash with the app's own weather structs.
    // An empty optional or an invalid date/time means "not delivered".

    struct SCurrent
    {
        std::optional<double> fTemperatureC;
        std::optional<double> fHumidityPercent;
        std::optional<int> nWeatherCode;                //!< WMO code
        std::optional<double> fWindGustsKmh;
        bool bIsDay = true;
    };

    struct SHour
    {
        QDateTime oTime;                                //!< start of the hour, UTC
        std::optional<double> fTemperatureC;
        std::optional<int> nWeatherCode;
        std::optional<int> nPrecipitationProbability;   //!< percent
        bool bIsDay = true;
    };

    struct SDay
    {
        QDate oDate;                                    //!< date at the location
        std::optional<double> fMaxC;
        std::optional<double> fMinC;
        QDateTime oSunrise;                             //!< UTC
        QDateTime oSunset;                              //!< UTC
    };

    struct SWeatherData
    {
        SCurrent oCurrent;
        QList<SHour> aHourly;                           //!< 24 hours from the current one
        QList<SDay> aDaily;                             //!< today and tomorrow
    };


public:
    CWeatherController(QObject* parent = nullptr);

    //! Request the weather for a location. The result arrives in NewWeather, or ErrorOccurred.
    void FetchWeather(double fLatitude, double fLongitude);

signals:

    void NewWeather(const CWeatherController::SWeatherData& oWeather);
    void ErrorOccurred(const QString& sErrorMessage);

private slots:

    void OnReplyFinished(QNetworkReply* pReply);

private: // Member variables

    QNetworkAccessManager m_oNetworkManager;

private: // Static member functions

    static SWeatherData ParseWeather(const QJsonObject& oJson);

};
