#include "dconfigmanager.h"
#include <QDBusReply>
#include <QDBusMetaType>
#include <QDebug>
#include <QDBusArgument>

DConfigManager::DConfigManager(const QString &appId, const QString &name, 
                               const QString &subPath, QObject *parent)
    : QObject(parent)
    , m_appId(appId)
    , m_name(name)
    , m_subPath(subPath)
    , m_interface(nullptr)
    , m_systemBus(QDBusConnection::systemBus())
{
    // Acquire manager path from ConfigManager
    qDebug() << "DConfigManager: Acquiring manager for" << appId << name << subPath;
    QDBusInterface configManager("org.desktopspec.ConfigManager",
                                 "/org/desktopspec/ConfigManager",
                                 "org.desktopspec.ConfigManager",
                                 m_systemBus);
    
    QDBusReply<QDBusObjectPath> reply = configManager.call("acquireManager", 
                                                            appId, name, subPath);
    if (!reply.isValid()) {
        qWarning() << "Failed to acquire DConfig manager:" << reply.error().message();
        
        // Fallback to local file
        QByteArray envDir = qgetenv("DS_KEYBINDING_CONFIG_DIR");
        QString configDir = envDir.isEmpty() ? "/usr/share/dsg/configs/org.deepin.dde.keybinding/" : QString::fromUtf8(envDir);
        QString filePath = QDir(configDir).filePath(subPath + ".json");
        
        qDebug() << "Attempting local fallback with file:" << filePath;
        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            if (!doc.isNull() && doc.isObject()) {
                m_localConfig = doc.object();
                m_useLocalConfig = true;
                qDebug() << "Loaded local config successfully.";
                return;
            } else {
                qWarning() << "Failed to parse local config JSON.";
            }
        } else {
            qWarning() << "Failed to open local config file.";
        }
        return;
    }
    
    QString path = reply.value().path();
    qDebug() << "DConfigManager: Acquired path:" << path;
    m_interface = new QDBusInterface("org.desktopspec.ConfigManager",
                                     path,
                                     "org.desktopspec.ConfigManager.Manager",
                                     m_systemBus,
                                     this);
    
    if (!m_interface->isValid()) {
        qWarning() << "Failed to create DConfig interface:" << m_interface->lastError().message();
        delete m_interface;
        m_interface = nullptr;
        return;
    }
    
    // Connect to value changed signal
    m_systemBus.connect("org.desktopspec.ConfigManager", path,
                       "org.desktopspec.ConfigManager.Manager", "valueChanged",
                       this, SLOT(onValueChanged(QString)));
}

DConfigManager::~DConfigManager()
{
    if (m_interface) {
        delete m_interface;
    }
}

QVariant DConfigManager::value(const QString &key) const
{
    if (m_useLocalConfig) {
        if (m_localConfig.contains(key)) {
            QJsonValue val = m_localConfig.value(key);
            // DConfig stores values in a "value" field usually? 
            // The dummy config has "key": { "value": ... } structure.
            if (val.isObject()) {
                QJsonObject obj = val.toObject();
                if (obj.contains("value")) {
                    return obj.value("value").toVariant();
                }
            }
            return val.toVariant();
        }
        return QVariant();
    }

    if (!m_interface) {
        return QVariant();
    }
    
    QDBusReply<QDBusVariant> reply = m_interface->call("value", key);
    if (!reply.isValid()) {
        qWarning() << "Failed to get value for key" << key << ":" << reply.error().message();
        return QVariant();
    }
    
    return reply.value().variant();
}

bool DConfigManager::setValue(const QString &key, const QVariant &value)
{
    if (!m_interface) {
        return false;
    }
    
    QDBusReply<void> reply = m_interface->call("setValue", key, QVariant::fromValue(QDBusVariant(value)));
    if (!reply.isValid()) {
        qWarning() << "Failed to set value for key" << key << ":" << reply.error().message();
        return false;
    }
    
    return true;
}

QString DConfigManager::valueString(const QString &key) const
{
    return value(key).toString();
}

bool DConfigManager::valueBool(const QString &key) const
{
    return value(key).toBool();
}

int DConfigManager::valueInt(const QString &key) const
{
    return value(key).toInt();
}

qint64 DConfigManager::valueInt64(const QString &key) const
{
    return value(key).toLongLong();
}

double DConfigManager::valueDouble(const QString &key) const
{
    return value(key).toDouble();
}

QStringList DConfigManager::valueStringList(const QString &key) const
{
    QVariant v = value(key);
    if (v.canConvert<QStringList>()) {
        return v.toStringList();
    }
    
    // Handle DBus variant list
    if (v.canConvert<QDBusArgument>()) {
        QStringList result;
        QDBusArgument arg = v.value<QDBusArgument>();
        arg.beginArray();
        while (!arg.atEnd()) {
            QDBusVariant dbusVar;
            arg >> dbusVar;
            result.append(dbusVar.variant().toString());
        }
        arg.endArray();
        return result;
    }
    
    return QStringList();
}

QList<qint64> DConfigManager::valueInt64List(const QString &key) const
{
    QVariant v = value(key);
    QList<qint64> result;
    
    if (v.canConvert<QDBusArgument>()) {
        QDBusArgument arg = v.value<QDBusArgument>();
        arg.beginArray();
        while (!arg.atEnd()) {
            QDBusVariant dbusVar;
            arg >> dbusVar;
            result.append(dbusVar.variant().toLongLong());
        }
        arg.endArray();
    }
    
    return result;
}

QStringList DConfigManager::listKeys() const
{
    if (m_useLocalConfig) {
        return m_localConfig.keys();
    }

    if (!m_interface) {
        return QStringList();
    }
    
    QDBusReply<QStringList> reply = m_interface->call("keyList");
    if (!reply.isValid()) {
        qWarning() << "Failed to list keys:" << reply.error().message();
        return QStringList();
    }
    
    return reply.value();
}

bool DConfigManager::reset(const QString &key)
{
    if (!m_interface) {
        return false;
    }
    
    QDBusReply<void> reply = m_interface->call("reset", key);
    return reply.isValid();
}

bool DConfigManager::resetAll()
{
    QStringList keys = listKeys();
    for (const QString &key : keys) {
        reset(key);
    }
    return true;
}

void DConfigManager::onValueChanged(const QString &key)
{
    emit valueChanged(key);
}
