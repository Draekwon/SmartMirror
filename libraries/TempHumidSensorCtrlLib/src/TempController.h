#pragma once

#include <QObject>
#include <QTimer>

class CTempController final : public QObject 
{
    Q_OBJECT
public:
    //! Number of Measurements per 1 second for continuous measurement (value is multiplied by 10)
    enum class EContinuousMeasurementFrequency : int
    {
        e_0_5s = 5,
        e_1s   = 10, 
        e_2s   = 20, 
        e_4s   = 40, 
        e_10s  = 100  
    };


public:
    CTempController();
    ~CTempController() override;

    // Delete copy constructor and assignment operator to satisfy the rule of three
    CTempController(const CTempController&) = delete;
    CTempController& operator=(const CTempController&) = delete;

    //! Start a single measurement. The result will be available in the NewMeasurement signal after a short delay.
    void StartSingleMeasurement();
    //! Cancel any ongoing measurements (single or continuous)
    void CancelMeasurements();

    double GetTemperature() const;
    double GetHumidity() const;

signals:

    void ErrorOccurred(const QString& sErrorMessage);
    void NewMeasurement(double fTemperature, double fHumidity);

private slots:

    void OnMeasurement();

private: // Member variables

    QTimer m_oMeasurementTimer;

    double m_fTemperature;
    double m_fHumidity;
    int m_nI2C_FileDescriptor;

private: // Static member functions

    // Check the CRC8 checksum of the data received from the sensor
    static bool CheckCrc8(const quint16 nData, const quint8 nChecksum);

    static double CalculateTemperature(quint16 nRawValue);
    static double CalculateHumidity(quint16 nRawValue);

};