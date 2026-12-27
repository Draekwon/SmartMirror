#include "SettingsHandler.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>



CSettingsHandler::CSettingsHandler(QObject *parent) 
    : QObject(parent)
    , m_oFileWatcher(this)
{
    m_sSettingsFilePath = QCoreApplication::applicationDirPath() + "/settings.json";
    WatchSettingsFile();
}

SPresentationSettings CSettingsHandler::GetSettings() const 
{ 
    return m_oCurrentSettings;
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
        const auto oJson = m_oCurrentSettings.ToJson();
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

    m_oCurrentSettings = SPresentationSettings::FromJson(oJsonDoc.object());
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
    LoadSettings();
    if (oOldSettings != m_oCurrentSettings)
    {
        emit SettingsChanged(m_oCurrentSettings);
    }
}


void CSettingsHandler::WatchSettingsFile() 
{
    LoadSettings(); // Load settings initially
    m_oFileWatcher.addPath(m_sSettingsFilePath);
    connect(&m_oFileWatcher, &QFileSystemWatcher::fileChanged, 
        this, &CSettingsHandler::OnSettingsFileChanged);
}