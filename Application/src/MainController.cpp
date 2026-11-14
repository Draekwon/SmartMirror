#include "MainController.h"
#include <QDebug>

const QString I2C_DEVICE_PATH = QStringLiteral("/dev/i2c-1");
constexpr int CLIMATE_MEASUREMENT_INTERVAL_MS = 1000 * 60 * 5;


CMainController::CMainController(QObject *parent) 
    : QObject(parent)
    , m_oClimateController(this)
    , m_oClimateMeasurementTimer(this)
{
    if (m_oClimateController.ConnectToSensor(I2C_DEVICE_PATH, CClimateController::ESensorAddress::eAddressPinLow))
    {
        connect(&m_oClimateController, &CClimateController::ErrorOccurred, this, &CMainController::OnClimateErrorOccurred);
        connect(&m_oClimateController, &CClimateController::NewMeasurement, this, &CMainController::OnNewClimateMeasurement);
        connect(&m_oClimateMeasurementTimer, &QTimer::timeout, this, &CMainController::OnClimateTimerTimeout);

        m_oClimateMeasurementTimer.setInterval(CLIMATE_MEASUREMENT_INTERVAL_MS);
        m_oClimateMeasurementTimer.setSingleShot(true);

        m_oClimateController.StartSingleMeasurement();
    }
    else
    {
        qCritical() << "Failed to connect to climate sensor at" << I2C_DEVICE_PATH;
    }
}




void CMainController::OnClimateTimerTimeout() 
{
    m_oClimateController.StartSingleMeasurement();
}

void CMainController::OnNewClimateMeasurement(double fTemperature, double fHumidity) 
{
    qInfo() << "New climate measurement: Temperature =" << fTemperature << "°C, Humidity =" << fHumidity << "%";
    m_oClimateMeasurementTimer.start();
}

void CMainController::OnClimateErrorOccurred(const QString &sErrorMessage) 
{
    qCritical() << "Climate sensor error:" << sErrorMessage;
    m_oClimateMeasurementTimer.start();
}