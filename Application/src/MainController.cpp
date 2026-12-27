#include "MainController.h"

#include "GlobalFunctions.h"
#include <QDebug>


const QString I2C_DEVICE_PATH = QStringLiteral("/dev/i2c-1");
constexpr int CLIMATE_MEASUREMENT_INTERVAL_MS = 1000 * 60 * 1; // 1 minute

constexpr int WEATHER_UPDATE_INTERVAL_MS = 1000 * 60 * 15; // 15 minutes
constexpr int WEATHER_UPDATE_RETRY_INTERVAL_MS = 1000 * 60 * 1; // 1 minute


CMainController::CMainController(const CUiController::SOptions& oUiOptions, QObject *parent)
    : QObject(parent)
    , m_oSettingsHandler(this)
    , m_oMirrorState(this)
    , m_oUiController(m_oMirrorState, this)
    , m_oClimateController(this)
    , m_oWeatherController(this)
    , m_oClimateMeasurementTimer(this)
    , m_oWeatherUpdateTimer(this)
{
    connect(&m_oSettingsHandler, &CSettingsHandler::PresentationSettingsChanged, 
        this, &CMainController::OnSettingsChanged);
    OnSettingsChanged(m_oSettingsHandler.GetPresentationSettings());
    connect(&m_oSettingsHandler, &CSettingsHandler::LocationSettingsChanged,
        this, &CMainController::OnWeatherUpdateTimerTimeout);

    SetupWeatherFetching();

    if (RunningOnRaspberryPi())
    {
        SetupClimateSensor();
    }
    else
    {
        qInfo("Not a Raspberry Pi: the climate sensor is left alone, /dev/i2c-1 is "
              "a different bus here.");
        m_oMirrorState.SetClimateError(QStringLiteral("No sensor on this machine (not a Raspberry Pi)"));
    }

    if (!m_oUiController.Start(oUiOptions))
    {
        qCritical("The QML scene failed to load, see the errors above.");
    }
}

void CMainController::SetupClimateSensor() 
{
    // Ensure the timer interval is bigger than the time it takes to perform a measurement, 
    // which is about 15 ms for the SHT3x sensor.
    static_assert(CLIMATE_MEASUREMENT_INTERVAL_MS > 25);

    connect(&m_oClimateController, &CClimateController::ErrorOccurred, this, &CMainController::OnClimateErrorOccurred);

    if (m_oClimateController.ConnectToSensor(I2C_DEVICE_PATH, CClimateController::ESensorAddress::eAddressPinLow))
    {
        connect(&m_oClimateController, &CClimateController::NewMeasurement, this, &CMainController::OnNewClimateMeasurement);
        connect(&m_oClimateMeasurementTimer, &QTimer::timeout, this, &CMainController::OnClimateTimerTimeout);

        m_oClimateMeasurementTimer.setTimerType(Qt::CoarseTimer);
        m_oClimateMeasurementTimer.setInterval(CLIMATE_MEASUREMENT_INTERVAL_MS);
        OnClimateTimerTimeout(); // Take the first measurement immediately
        m_oClimateMeasurementTimer.start();
    }
    else
    {
        qCritical() << QStringLiteral("Failed to connect to climate sensor at %1").arg(I2C_DEVICE_PATH);
    }
}
void CMainController::SetupWeatherFetching() 
{
    connect(&m_oWeatherController, &CWeatherController::ErrorOccurred, this, &CMainController::OnWeatherErrorOccurred);
    connect(&m_oWeatherController, &CWeatherController::NewWeather, this, &CMainController::OnNewWeatherDataReceived);
    connect(&m_oWeatherUpdateTimer, &QTimer::timeout, this, &CMainController::OnWeatherUpdateTimerTimeout);

    m_oWeatherUpdateTimer.setTimerType(Qt::VeryCoarseTimer);
    m_oWeatherUpdateTimer.setSingleShot(true);
    OnWeatherUpdateTimerTimeout(); // Fetch the first weather data immediately
    m_oWeatherUpdateTimer.start(WEATHER_UPDATE_INTERVAL_MS);
}

void CMainController::OnSettingsChanged(const SPresentationSettings &oNewSettings) 
{
    m_oMirrorState.SetSettings(oNewSettings);
}

void CMainController::OnClimateTimerTimeout() 
{
  m_oClimateController.StartSingleMeasurement();
}

void CMainController::OnNewClimateMeasurement(double fTemperature, double fHumidity) 
{
    qInfo() << "New climate measurement: Temperature =" << fTemperature << "°C, Humidity =" << fHumidity << "%";
    m_oMirrorState.SetClimate({ fTemperature, fHumidity });
}

void CMainController::OnClimateErrorOccurred(const QString &sErrorMessage) 
{
    qCritical() << "Climate sensor error:" << sErrorMessage;
    m_oMirrorState.SetClimateError(sErrorMessage);
}

void CMainController::OnWeatherUpdateTimerTimeout() 
{
    const auto oLocation = m_oSettingsHandler.GetLocationSettings();
    m_oWeatherController.FetchWeather(oLocation.fLatitude, oLocation.fLongitude); 
}

void CMainController::OnNewWeatherDataReceived(const CWeatherController::SWeatherData &oWeather) 
{
    qInfo() << "New weather data received: Current temperature =" << oWeather.oCurrent.fTemperatureC
            << "°C, Humidity =" << oWeather.oCurrent.fHumidityPercent
            << "%, Weather code =" << oWeather.oCurrent.nWeatherCode
            << ", Wind gusts =" << oWeather.oCurrent.fWindGustsKmh
            << "km/h, Is day =" << oWeather.oCurrent.bIsDay;

    SWeather oMirrorWeather;

    oMirrorWeather.oCurrent.fTemperatureC = oWeather.oCurrent.fTemperatureC;
    oMirrorWeather.oCurrent.fHumidityPercent = oWeather.oCurrent.fHumidityPercent;
    oMirrorWeather.oCurrent.nWeatherCode = oWeather.oCurrent.nWeatherCode;
    oMirrorWeather.oCurrent.fWindGustsKmh = oWeather.oCurrent.fWindGustsKmh;
    oMirrorWeather.oCurrent.bIsDay = oWeather.oCurrent.bIsDay;

    for (const auto& oHour : oWeather.aHourly)
    {
        SHourlyForecast oMirrorHour;
        oMirrorHour.oTime = oHour.oTime;
        oMirrorHour.fTemperatureC = oHour.fTemperatureC;
        oMirrorHour.nWeatherCode = oHour.nWeatherCode;
        oMirrorHour.nPrecipitationProbability = oHour.nPrecipitationProbability;
        oMirrorHour.bIsDay = oHour.bIsDay;

        oMirrorWeather.aHourly.append(oMirrorHour);
    }

    for (const auto& oDay : oWeather.aDaily)
    {
        SDailyForecast oMirrorDay;
        oMirrorDay.oDate = oDay.oDate;
        oMirrorDay.fMaxC = oDay.fMaxC;
        oMirrorDay.fMinC = oDay.fMinC;
        oMirrorDay.oSunrise = oDay.oSunrise;
        oMirrorDay.oSunset = oDay.oSunset;

        oMirrorWeather.aDaily.append(oMirrorDay);
    }

    m_oMirrorState.SetWeather(oMirrorWeather);

    m_oWeatherUpdateTimer.start(WEATHER_UPDATE_INTERVAL_MS);
}

void CMainController::OnWeatherErrorOccurred(const QString &sErrorMessage) 
{
    qCritical() << "Weather fetching error:" << sErrorMessage;
    m_oMirrorState.SetWeatherError(sErrorMessage);
    m_oWeatherUpdateTimer.start(WEATHER_UPDATE_RETRY_INTERVAL_MS);
}


bool CMainController::TakeScreenshot(const QString &sFilePath) const
{
    return m_oUiController.SaveScreenshot(sFilePath);
}