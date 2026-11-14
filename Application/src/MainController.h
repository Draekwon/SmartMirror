#pragma once

#include <QObject>
#include <QTimer>

#include "MirrorState.h"
#include "UiController.h"
#include "ClimateController.h"


class CMainController : public QObject
{
    Q_OBJECT

public:
    //! Writes what the providers deliver into oMirrorState, which must outlive this object.
    explicit CMainController(const CUiController::SOptions& oUiOptions, QObject *parent = nullptr);

private:
// setup methods
    void SetupClimateSensor();

private slots:

    void OnClimateTimerTimeout();
    void OnNewClimateMeasurement(double fTemperature, double fHumidity);
    void OnClimateErrorOccurred(const QString& sErrorMessage);


public:
// functions for testing, not used in the app itself
    bool TakeScreenshot(const QString& sFilePath) const;



private:

    CMirrorState m_oMirrorState;
    CUiController m_oUiController;
    CClimateController m_oClimateController;
    QTimer m_oClimateMeasurementTimer;

};