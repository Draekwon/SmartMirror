#pragma once

#include <QObject>
#include <QTimer>

#include "MirrorState.h"
#include "UiController.h"
#include "ClimateController.h"
#include "WeatherController.h"
#include "TransitController.h"
#include "SettingsHandler.h"


class CMainController : public QObject
{
    Q_OBJECT

public:
    explicit CMainController(const CUiController::SOptions& oUiOptions, QObject *parent = nullptr);

private:
// setup methods
    void SetupClimateSensor();
    void SetupWeatherFetching();
    void SetupTransitFetching();

private slots:

    void OnSettingsChanged(const SPresentationSettings& oNewSettings);
    void OnTransitSettingsChanged(const QList<SettingTypes::STransitStop>& aNewTransitStops);

    // climate sensor slots
    void OnClimateTimerTimeout();
    void OnNewClimateMeasurement(double fTemperature, double fHumidity);
    void OnClimateErrorOccurred(const QString& sErrorMessage);

    // weather fetching slots
    void OnWeatherUpdateTimerTimeout();
    void OnNewWeatherDataReceived(const CWeatherController::SWeatherData& oWeather);
    void OnWeatherErrorOccurred(const QString& sErrorMessage);

    // transit slots
    void OnTransitUpdateTimerTimeout();
    void OnNewDepartures(const QString& sStopKey, const QList<CTransitController::SDeparture>& aDepartures);
    void OnTransitErrorOccurred(const QString& sStopKey, const QString& sErrorMessage);

private: 
// helper
    //! maps from CTransitController::EProduct (library type) to ETransitProduct defined in MirrorTypes.h
    static ETransitProduct MapTransitProduct(CTransitController::EProduct eProduct);

public:
// functions for testing, not used in the app itself
    bool TakeScreenshot(const QString& sFilePath) const;

private:

    CSettingsHandler m_oSettingsHandler;
    CMirrorState m_oMirrorState;
    CUiController m_oUiController;

    CClimateController m_oClimateController;
    CWeatherController m_oWeatherController;
    CTransitController m_oTransitController;

    QTimer m_oClimateMeasurementTimer;
    QTimer m_oWeatherUpdateTimer;
    QTimer m_oTransitUpdateTimer;

};