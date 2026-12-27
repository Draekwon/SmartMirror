#pragma once

#include <QObject>
#include <QTimer>

#include "MirrorState.h"
#include "UiController.h"
#include "ClimateController.h"
#include "WeatherController.h"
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

private slots:

    void OnSettingsChanged(const SPresentationSettings& oNewSettings);

    // climate sensor slots
    void OnClimateTimerTimeout();
    void OnNewClimateMeasurement(double fTemperature, double fHumidity);
    void OnClimateErrorOccurred(const QString& sErrorMessage);

    // weather fetching slots
    void OnWeatherUpdateTimerTimeout();
    void OnNewWeatherDataReceived(const CWeatherController::SWeatherData& oWeather);
    void OnWeatherErrorOccurred(const QString& sErrorMessage);

public:
// functions for testing, not used in the app itself
    bool TakeScreenshot(const QString& sFilePath) const;

private:

    CSettingsHandler m_oSettingsHandler;
    CMirrorState m_oMirrorState;
    CUiController m_oUiController;

    CClimateController m_oClimateController;
    CWeatherController m_oWeatherController;

    QTimer m_oClimateMeasurementTimer;
    QTimer m_oWeatherUpdateTimer;

};