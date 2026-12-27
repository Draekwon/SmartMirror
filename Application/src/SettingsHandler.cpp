#include "SettingsHandler.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>


const QString SETTINGS_FILE_NAME = QStringLiteral("settings.json");

const QString KEY_PRESENTATION_SETTINGS = QStringLiteral("presentation_settings");
const QString KEY_LOCATION_SETTINGS = QStringLiteral("location_settings");

const QString KEY_LOCATION_LATITUDE = QStringLiteral("location_latitude");
const QString KEY_LOCATION_LONGITUDE = QStringLiteral("location_longitude");


CSettingsHandler::CSettingsHandler(QObject *parent) 
    : QObject(parent)
    , m_oFileWatcher(this)
{
    m_sSettingsFilePath = QCoreApplication::applicationDirPath() + "/" + SETTINGS_FILE_NAME;
    WatchSettingsFile();
}

SPresentationSettings CSettingsHandler::GetPresentationSettings() const 
{ 
    return m_oCurrentSettings;
}

CSettingsHandler::SLocation CSettingsHandler::GetLocationSettings() const 
{
  return m_oCurrentLocation;
}

void CSettingsHandler::LoadSettings() 
{ 
    QFile oSettingsFile(m_sSettingsFilePath);

    // Settings do not exist: create a default settings file and return default settings.
    if (!oSettingsFile.exists())
    {
        qInfo() << "Settings file does not exist:" << m_sSettingsFilePath;
        qInfo() << "Creating a default settings file.";
        
        m_oCurrentSettings = SPresentationSettings(); // Reset to default settings
        m_oCurrentLocation = SLocation(); // Reset to default location

        const auto oPresentationSettings = m_oCurrentSettings.ToJson();
        const auto oLocationSettings = m_oCurrentLocation.ToJson();
        QJsonObject oJson;
        oJson.insert(KEY_PRESENTATION_SETTINGS, oPresentationSettings);
        oJson.insert(KEY_LOCATION_SETTINGS, oLocationSettings);
        QJsonDocument oJsonDoc(oJson);
        if (!oSettingsFile.open(QIODevice::WriteOnly))
        {
            qWarning() << "Failed to create default settings file:" << m_sSettingsFilePath;
            return;
        }
        oSettingsFile.write(oJsonDoc.toJson());
        oSettingsFile.close();
        return;
    }

    // Settings exist: load them from the file.
    if (!oSettingsFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qWarning() << "Failed to open settings file for reading:" << m_sSettingsFilePath;
        return;
    }

    QJsonDocument oJsonDoc = QJsonDocument::fromJson(oSettingsFile.readAll());
    oSettingsFile.close();

    if (!oJsonDoc.isObject())
    {
        qWarning() << "Settings file is not a valid JSON object:" << m_sSettingsFilePath;
        return;
    }

    const auto oPresentationSettingsJson = oJsonDoc.object().value(KEY_PRESENTATION_SETTINGS).toObject();
    const auto oLocationSettingsJson = oJsonDoc.object().value(KEY_LOCATION_SETTINGS).toObject();

    m_oCurrentSettings = SPresentationSettings::FromJson(oPresentationSettingsJson);
    m_oCurrentLocation = SLocation::FromJson(oLocationSettingsJson);

    qInfo() << "Loaded settings from file:" << m_sSettingsFilePath;
    return; 
}


void CSettingsHandler::OnSettingsFileChanged(const QString& sPath) 
{
    if (!QFile::exists(sPath))
    {
        qWarning() << "Settings file was removed:" << sPath;
        return;
    }

    if (!m_oFileWatcher.files().contains(sPath))    
    // The file was removed and re-added, so we need to re-add it to the watcher.
    {
        m_oFileWatcher.addPath(sPath);
    }

    const auto oOldSettings = m_oCurrentSettings;
    const auto oOldLocation = m_oCurrentLocation;
    LoadSettings();
    if (oOldSettings != m_oCurrentSettings)
    {
        emit PresentationSettingsChanged(m_oCurrentSettings);
    }
    if (oOldLocation != m_oCurrentLocation)
    {
        emit LocationSettingsChanged(m_oCurrentLocation);
    }
}


void CSettingsHandler::WatchSettingsFile() 
{
    LoadSettings(); // Load settings initially
    m_oFileWatcher.addPath(m_sSettingsFilePath);
    connect(&m_oFileWatcher, &QFileSystemWatcher::fileChanged, 
        this, &CSettingsHandler::OnSettingsFileChanged);
}

QJsonObject CSettingsHandler::SLocation::ToJson() const 
{ 
    QJsonObject oJson;

    oJson.insert(KEY_LOCATION_LATITUDE, fLatitude);
    oJson.insert(KEY_LOCATION_LONGITUDE, fLongitude);

    return oJson; 
}

CSettingsHandler::SLocation CSettingsHandler::SLocation::FromJson(const QJsonObject &oJson) 
{
    SLocation oLocation;

    oLocation.fLatitude = oJson.value(KEY_LOCATION_LATITUDE).toDouble(oLocation.fLatitude);
    oLocation.fLongitude = oJson.value(KEY_LOCATION_LONGITUDE).toDouble(oLocation.fLongitude);
    
    return oLocation;
}