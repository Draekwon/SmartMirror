#pragma once

#include <QObject>
#include <QFileSystemWatcher>
#include "MirrorTypes.h"


class CSettingsHandler : public QObject 
{
    Q_OBJECT

    public:

    struct SLocation
    {
        // default location is Berlin, Germany
        double fLatitude = 52.52;
        double fLongitude = 13.40;

        QJsonObject ToJson() const;
        static SLocation FromJson(const QJsonObject& oJson);

        bool operator==(const SLocation& oOther) const = default;
    };

    public:
        explicit CSettingsHandler(QObject *parent = nullptr);

        SPresentationSettings GetPresentationSettings() const;
        SLocation GetLocationSettings() const;

    signals:
        //! Emitted when the settings file changes and new settings are loaded.
        void PresentationSettingsChanged(const SPresentationSettings& oNewSettings);
        void LocationSettingsChanged(const SLocation& oNewLocation);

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
        SLocation m_oCurrentLocation;

};