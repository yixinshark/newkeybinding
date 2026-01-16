#include "translationmanager.h"

#include <QCoreApplication>
#include <QTranslator>
#include <QDebug>
#include <QLocale>
#include <QDir>

TranslationManager::TranslationManager(QObject *parent)
    : QObject(parent)
{
    m_currentLanguage = QLocale::system().name();
}

TranslationManager::~TranslationManager()
{
    qDeleteAll(m_translators);
}

void TranslationManager::init()
{
    reload();
}

void TranslationManager::reload()
{
    qDeleteAll(m_translators);
    m_translators.clear();

    m_currentLanguage = QLocale::system().name();
    
    QDir dir(getTranslationPath());
    if (!dir.exists()) {
        qWarning() << "Translation directory does not exist:" << dir.absolutePath();
        return;
    }

    // Iterate over all subdirectories (each is an appId)
    QStringList appDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &appId : appDirs) {
        QDir appDir(dir.filePath(appId));
        
        // Strategy 1: Look for {appId}_{lang}.qm (Standard)
        QString fileName = QString("%1_%2.qm").arg(appId).arg(m_currentLanguage);
        
        if (appDir.exists(fileName)) {
            QTranslator *translator = new QTranslator(this);
            if (translator->load(appDir.absoluteFilePath(fileName))) {
                qInfo() << "Loaded translator for appId:" << appId << "from" << appDir.absoluteFilePath(fileName);
                m_translators.insert(appId, translator);
            } else {
                delete translator;
            }
        }
    }
}

QString TranslationManager::translate(const QString &appId, const QString &key) const
{
    if (m_translators.contains(appId)) {
        // Use appId as context as per proposal
        QString result = m_translators[appId]->translate(appId.toUtf8().constData(), key.toUtf8().constData());
        if (!result.isEmpty()) {
            return result;
        }
    }
    return key; // Fallback to key
}

void TranslationManager::onLocaleChanged()
{
    reload();
}

QString TranslationManager::getTranslationPath() const
{
    QString envPath = qEnvironmentVariable("DDE_SHORTCUT_I18N_PATH");
    if (!envPath.isEmpty()) {
        return envPath;
    }
    return "/usr/share/deepin/org.deepin.dde.keybinding/translations";
}
