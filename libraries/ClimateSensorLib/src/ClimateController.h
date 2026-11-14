#pragma once

#include <QObject>
#include <QTimer>
#include <optional>


/*!
    \brief Controller for the climate sensor SHT3x.
        --> https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf
 */
class CClimateController final : public QObject 
{
    Q_OBJECT
public:

    enum class ESensorAddress : quint8
    {
        eAddressPinLow = 0x44,
        eAddressPinHigh = 0x45
    };


public:
    CClimateController(QObject* parent = nullptr);
    ~CClimateController() override;

    // Delete copy constructor and assignment operator to satisfy the rule of three
    CClimateController(const CClimateController&) = delete;
    CClimateController& operator=(const CClimateController&) = delete;

    //! Connect to the climate sensor via I2C. Returns true on success, false on failure.
    //! If the connection is already established, it will be closed first.
    //! This function does not guarantee that the sensor is actually present at the given address, 
    //! it only opens the I2C device and sets the slave address.
    //! \param sDevicePath The path to the I2C device, e.g. "/dev/i2c-1"
    //! \param eSensorAddress The I2C address of the sensor.
    //! \return True on success, false on failure.
    bool ConnectToSensor(const QString& sDevicePath, const ESensorAddress eSensorAddress = ESensorAddress::eAddressPinLow);
    //! Disconnect from the climate sensor, stop timers and reset the last measured values. 
    //! Safe to call even if not connected.
    void DisconnectFromSensor();

    //! Start a single measurement. The result will be available in the NewMeasurement signal after a short delay.
    void StartSingleMeasurement();

    //! Last measured temperature in Celsius. Only valid after first measurement.
    std::optional<double> GetTemperature() const;
    //! Last measured humidity in percent. Only valid after first measurement.
    std::optional<double> GetHumidity() const;

signals:

    void ErrorOccurred(const QString& sErrorMessage);
    void NewMeasurement(double fTemperature, double fHumidity);

private slots:

    void OnMeasurement();

private: // Member variables

    QTimer m_oMeasurementTimer;

    std::optional<double> m_fTemperature;
    std::optional<double> m_fHumidity;
    int m_nI2C_FileDescriptor;

private: // Static member functions

    // Check the CRC8 checksum of the data received from the sensor
    static bool CheckCrc8(const quint16 nData, const quint8 nChecksum);

    static double CalculateTemperature(quint16 nRawValue);
    static double CalculateHumidity(quint16 nRawValue);

};