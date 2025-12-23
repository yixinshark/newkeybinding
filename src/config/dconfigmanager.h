#ifndef DCONFIGMANAGER_H
#define DCONFIGMANAGER_H

#include <QObject>
#include <QString>
#include <QVariant>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QMap>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFile>
#include <QDir>

class DConfigManager : public QObject 
{
    Q_OBJECT
    
public:
    explicit DConfigManager(const QString &appId, const QString &name, 
                           const QString &subPath = QString(), 
                           QObject *parent = nullptr);
    ~DConfigManager();
    
    bool isValid() const { return m_interface != nullptr || m_useLocalConfig; }
    QString subPath() const { return m_subPath; }
    
    QVariant value(const QString &key) const;
    bool setValue(const QString &key, const QVariant &value);
    
    QString valueString(const QString &key) const;
    bool valueBool(const QString &key) const;
    int valueInt(const QString &key) const;
    qint64 valueInt64(const QString &key) const;
    double valueDouble(const QString &key) const;
    QStringList valueStringList(const QString &key) const;
    QList<qint64> valueInt64List(const QString &key) const;
    
    QStringList listKeys() const;
    bool reset(const QString &key);
    bool resetAll();
    
signals:
    void valueChanged(const QString &key);
    
private slots:
    void onValueChanged(const QString &key);
    
private:
    QString m_appId;
    QString m_name;
    QString m_subPath;
    QDBusInterface *m_interface;
    QDBusConnection m_systemBus;
    
    // Local config fallback
    bool m_useLocalConfig;
    QJsonObject m_localConfig;
};

#endif // DCONFIGMANAGER_H
