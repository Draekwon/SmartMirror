#include "TempController.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>

static constexpr quint8 SINGLE_MEASURE_CMD[] = { 0x24, 0x00 };
static constexpr quint8 STOP_MEASURE_CMD[] = { 0x30, 0x93 };
static constexpr quint8 CRC8_POLYNOMIAL = 0x31; // x^8 + x^5 + x^4 + 1



CTempController::CTempController()
    : m_oMeasurementTimer(this)
    , m_fTemperature(0.0) 
    , m_fHumidity(0.0)
{
    m_oMeasurementTimer.setInterval(20);
    m_oMeasurementTimer.setSingleShot(true);
    connect(&m_oMeasurementTimer, &QTimer::timeout, this, &CTempController::OnMeasurement);


    m_nI2C_FileDescriptor = open("/dev/i2c-1", O_RDWR);
    // tell the I2C driver which device address we want to communicate with
    ioctl(m_nI2C_FileDescriptor, I2C_SLAVE, 0x44);
}

CTempController::~CTempController()
{
    close(m_nI2C_FileDescriptor);
}

void CTempController::StartSingleMeasurement()
{
    const auto nBytesWritten = ::write(m_nI2C_FileDescriptor, SINGLE_MEASURE_CMD, 2);
    if (nBytesWritten != 2)
    {
        emit ErrorOccurred(QStringLiteral("Failed to write to I2C device: %1")
                            .arg(qt_error_string(errno)));
        return;
    }
    m_oMeasurementTimer.start();
}

void CTempController::CancelMeasurements()
{
    m_oMeasurementTimer.stop();

    const auto nBytesWritten = ::write(m_nI2C_FileDescriptor, STOP_MEASURE_CMD, 2);
    if (nBytesWritten != 2)
    {
        emit ErrorOccurred(QStringLiteral("Failed to write to I2C device: %1")
                            .arg(qt_error_string(errno)));
        return;
    }
}

double CTempController::GetTemperature() const 
{
    return m_fTemperature;
}

double CTempController::GetHumidity() const
{
    return m_fHumidity;
}

void CTempController::OnMeasurement()
{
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

    emit NewMeasurement(m_fTemperature, m_fHumidity);
}

bool CTempController::CheckCrc8(const quint16 nData, const quint8 nChecksum)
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

double CTempController::CalculateTemperature(quint16 nRawValue)
{
    return -45 + 175 * (nRawValue / 65535.0);  // 2¹⁶-1 = 65535
}

double CTempController::CalculateHumidity(quint16 nRawValue)
{
    return 100 * (nRawValue / 65535.0);    // 2¹⁶-1 = 65535
}