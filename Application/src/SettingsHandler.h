#pragma once

#include <QObject>
#include <QFileSystemWatcher>
#include "MirrorTypes.h"
#include "SettingTypes.h"


class CSettingsHandler : public QObject 
{
    Q_OBJECT

    public:
        explicit CSettingsHandler(QObject *parent = nullptr);

        SPresentationSettings GetPresentationSettings() const;
        SettingTypes::SLocation GetLocationSettings() const;
        QList<SettingTypes::STransitStop> GetTransitStops() const;

    signals:
        //! Emitted when the settings file changes and new settings are loaded.
        void PresentationSettingsChanged(const SPresentationSettings& oNewSettings);
        void LocationSettingsChanged(const SettingTypes::SLocation& oNewLocation);
        void TransitSettingsChanged(const QList<SettingTypes::STransitStop>& oNewTransitStops);

    private slots:
        void OnSettingsFileChanged(const QString& sPath);

    private:
        //! Loads the settings from the settings file. 
        //! If the file does not exist, it creates a default settings file and returns default settings.
        void LoadSettings();
        void WatchSettingsFile();

    private: // members 
        QString m_sSettingsFilePath;
        QFileSystemWatcher m_oFileWatcher;

        SPresentationSettings m_oCurrentSettings;
        SettingTypes::SLocation m_oCurrentLocation;
        QList<SettingTypes::STransitStop> m_aCurrentTransitStops;

};