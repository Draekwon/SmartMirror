#include "MainController.h"

#include "GlobalFunctions.h"
#include <QDebug>


const QString I2C_DEVICE_PATH = QStringLiteral("/dev/i2c-1");
constexpr int CLIMATE_MEASUREMENT_INTERVAL_MS = 1000 * 60 * 1; // 1 minute


CMainController::CMainController(const CUiController::SOptions& oUiOptions, QObject *parent)
    : QObject(parent)
    , m_oSettingsHandler(this)
    , m_oMirrorState(this)
    , m_oUiController(m_oMirrorState, this)
    , m_oClimateController(this)
    , m_oClimateMeasurementTimer(this)
{
    connect(&m_oSettingsHandler, &CSettingsHandler::SettingsChanged, 
        this, &CMainController::OnSettingsChanged);
    OnSettingsChanged(m_oSettingsHandler.GetSettings());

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
        m_oClimateController.StartSingleMeasurement();
        m_oClimateMeasurementTimer.start();
    }
    else
    {
        qCritical() << QStringLiteral("Failed to connect to climate sensor at %1").arg(I2C_DEVICE_PATH);
    }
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
bool CMainController::TakeScreenshot(const QString &sFilePath) const
{
    return m_oUiController.SaveScreenshot(sFilePath);
}