#pragma once

#include <QObject>
#include <QTimer>
#include "ClimateController.h"



class CMainController : public QObject
{
    Q_OBJECT

public:
    explicit CMainController(QObject *parent = nullptr);


private slots:

    void OnClimateTimerTimeout();
    void OnNewClimateMeasurement(double fTemperature, double fHumidity);
    void OnClimateErrorOccurred(const QString& sErrorMessage);


private:
    CClimateController m_oClimateController;
    QTimer m_oClimateMeasurementTimer;

};