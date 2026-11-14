#include "ClimateController.h"
#include <cstdint>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <cerrno>
#include <QFile>

static constexpr quint8 SINGLE_MEASURE_CMD[] = { 0x24, 0x00 };
static constexpr quint8 CRC8_POLYNOMIAL = 0x31; // x^8 + x^5 + x^4 + 1


CClimateController::CClimateController(QObject* parent)
    : QObject(parent)
    , m_oMeasurementTimer(this)
    , m_fTemperature(std::nullopt)
    , m_fHumidity(std::nullopt)
    , m_nI2C_FileDescriptor(-1)
{
    m_oMeasurementTimer.setInterval(20);
    m_oMeasurementTimer.setSingleShot(true);
    connect(&m_oMeasurementTimer, &QTimer::timeout,
         this, &CClimateController::OnMeasurement);
}

CClimateController::~CClimateController()
{
    DisconnectFromSensor();
}

bool CClimateController::ConnectToSensor(const QString &sDevicePath,
                                         const ESensorAddress eSensorAddress) 
{
    if (m_nI2C_FileDescriptor >= 0) 
    {
        DisconnectFromSensor();
    }

    const auto sEncodedDevicePath = QFile::encodeName(sDevicePath);
    m_nI2C_FileDescriptor = open(sEncodedDevicePath.constData(), O_RDWR | O_CLOEXEC);
    if (m_nI2C_FileDescriptor < 0) 
    {
        emit ErrorOccurred(QStringLiteral("Failed to open I2C device: %1")
                           .arg(qt_error_string(errno)));
        return false;
    }
    // tell the I2C driver which device address we want to communicate with
    const int nResult = ioctl(m_nI2C_FileDescriptor, I2C_SLAVE, static_cast<quint8>(eSensorAddress));
    if (nResult < 0) 
    {
        const auto nErrno = errno; // save errno before any other system calls
        DisconnectFromSensor();
        emit ErrorOccurred(QStringLiteral("Failed to set I2C slave address: %1")
                           .arg(qt_error_string(nErrno)));
        return false;
    }
    return true;
}

void CClimateController::DisconnectFromSensor() 
{
    m_oMeasurementTimer.stop();
    m_fTemperature = std::nullopt;
    m_fHumidity = std::nullopt;

    if (m_nI2C_FileDescriptor >= 0) 
    {
        close(m_nI2C_FileDescriptor);
        m_nI2C_FileDescriptor = -1;
    }
}

void CClimateController::StartSingleMeasurement() {
    if (m_nI2C_FileDescriptor < 0) {
        emit ErrorOccurred("I2C device not connected");
        return;
    }
    if (m_oMeasurementTimer.isActive()) {
        emit ErrorOccurred("Measurement already in progress");
        return;
    }

    const auto nBytesWritten =
        ::write(m_nI2C_FileDescriptor, SINGLE_MEASURE_CMD, 2);
    if (nBytesWritten != 2) {
        emit ErrorOccurred(QStringLiteral("Failed to write to I2C device: %1")
                            .arg(qt_error_string(errno)));
        return;
    }
    m_oMeasurementTimer.start();
}

std::optional<double> CClimateController::GetTemperature() const 
{
    return m_fTemperature;
}

std::optional<double> CClimateController::GetHumidity() const
{
    return m_fHumidity;
}

void CClimateController::OnMeasurement()
{
    if (m_nI2C_FileDescriptor < 0) // should never happen here
    {
        emit ErrorOccurred("I2C device not connected");
        return;
    }
    
    quint8 pBuffer[6];
    const auto nBytesRead = ::read(m_nI2C_FileDescriptor, pBuffer, 6);
    if (nBytesRead != 6)
    {
        emit ErrorOccurred(QStringLiteral("Failed to read from I2C device: %1")
                            .arg(qt_error_string(errno)));
        return;
    }

    const quint16 nRawTemperature = static_cast<quint16>((pBuffer[0] << 8) | pBuffer[1]);
    if (!CheckCrc8(nRawTemperature, pBuffer[2]))
    {
        emit ErrorOccurred("Temperature CRC check failed");
        return;
    }

    const quint16 nRawHumidity = static_cast<quint16>((pBuffer[3] << 8) | pBuffer[4]);
    if (!CheckCrc8(nRawHumidity, pBuffer[5]))
    {
        emit ErrorOccurred("Humidity CRC check failed");
        return;
    }

    m_fTemperature = CalculateTemperature(nRawTemperature);
    m_fHumidity = CalculateHumidity(nRawHumidity);

    emit NewMeasurement(m_fTemperature.value(), m_fHumidity.value());
}

bool CClimateController::CheckCrc8(const quint16 nData, const quint8 nChecksum)
{
    quint8 crc = 0xFF;
    quint8 data[2] = { static_cast<quint8>(nData >> 8), static_cast<quint8>(nData & 0xFF) };
    for (int nByteCount = 0; nByteCount < 2; ++nByteCount) {
        crc ^= data[nByteCount];
        for (int nBitCount = 0; nBitCount < 8; ++nBitCount) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ CRC8_POLYNOMIAL;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc == nChecksum;
}

double CClimateController::CalculateTemperature(quint16 nRawValue)
{
    return -45 + 175 * (static_cast<double>(nRawValue) / UINT16_MAX);  // 2¹⁶-1 = 65535
}

double CClimateController::CalculateHumidity(quint16 nRawValue)
{
    return 100 * (static_cast<double>(nRawValue) / UINT16_MAX);    // 2¹⁶-1 = 65535
}