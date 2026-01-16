#include "audiocontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>

AudioController::AudioController(QObject *parent)
    : BaseController(parent)
    , m_audioInterface(nullptr)
{
    // 连接到音频服务
    m_audioInterface = new QDBusInterface(
        "org.deepin.dde.Audio1",
        "/org/deepin/dde/Audio1",
        "org.deepin.dde.Audio1",
        QDBusConnection::sessionBus(),
        this
    );
    
    if (!m_audioInterface->isValid()) {
        qWarning() << "Failed to connect to Audio service:" 
                   << m_audioInterface->lastError().message();
    }
}

AudioController::~AudioController()
{
    if (m_audioInterface) {
        delete m_audioInterface;
    }
}

QStringList AudioController::supportedActions() const
{
    return QStringList{
        "mute-toggle",
        "volume-up",
        "volume-down",
        "mic-mute-toggle"
    };
}

bool AudioController::execute(const QString &action, const QStringList &args)
{
    Q_UNUSED(args);
    
    if (action == "mute-toggle") {
        return toggleSinkMute();
    } else if (action == "volume-up") {
        return changeSinkVolume(true);
    } else if (action == "volume-down") {
        return changeSinkVolume(false);
    } else if (action == "mic-mute-toggle") {
        return toggleSourceMute();
    }
    
    qWarning() << "Unknown audio action:" << action;
    return false;
}

QString AudioController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"mute-toggle", "Toggle speaker mute"},
        {"volume-up", "Increase speaker volume"},
        {"volume-down", "Decrease speaker volume"},
        {"mic-mute-toggle", "Toggle microphone mute"}
    };
    return helpMap.value(action);
}

bool AudioController::toggleSinkMute()
{
    if (!m_audioInterface || !m_audioInterface->isValid()) {
        qWarning() << "Audio interface not available";
        return false;
    }
    
    // 获取默认 Sink 路径
    QString sinkPathStr = getDefaultSinkPath();
    if (sinkPathStr.isEmpty()) {
        return false;
    }
    
    // 创建 Sink 接口
    QDBusInterface sinkInterface(
        "org.deepin.dde.Audio1",
        sinkPathStr,
        "org.deepin.dde.Audio1.Sink",
        QDBusConnection::sessionBus()
    );
    
    // 获取当前静音状态
    QVariant muteVariant = sinkInterface.property("Mute");
    if (!muteVariant.isValid()) {
        qWarning() << "Failed to get mute property";
        return false;
    }
    
    bool currentMute = muteVariant.toBool();
    
    // 切换静音状态
    QDBusReply<void> reply = sinkInterface.call("SetMute", !currentMute);
    if (!reply.isValid()) {
        qWarning() << "Failed to set mute:" << reply.error().message();
        return false;
    }
    
    qDebug() << "Toggled sink mute:" << !currentMute;
    showOSD("AudioMute");
    
    return true;
}

bool AudioController::toggleSourceMute()
{
    if (!m_audioInterface || !m_audioInterface->isValid()) {
        qWarning() << "Audio interface not available";
        return false;
    }
    
    // 获取默认 Source 路径
    QString sourcePathStr = getDefaultSourcePath();
    if (sourcePathStr.isEmpty()) {
        return false;
    }
    
    // 创建 Source 接口
    QDBusInterface sourceInterface(
        "org.deepin.dde.Audio1",
        sourcePathStr,
        "org.deepin.dde.Audio1.Source",
        QDBusConnection::sessionBus()
    );
    
    // 获取当前静音状态
    QVariant muteVariant = sourceInterface.property("Mute");
    if (!muteVariant.isValid()) {
        qWarning() << "Failed to get mute property";
        return false;
    }
    
    bool currentMute = muteVariant.toBool();
    
    // 切换静音状态
    QDBusReply<void> reply = sourceInterface.call("SetMute", !currentMute);
    if (!reply.isValid()) {
        qWarning() << "Failed to set source mute:" << reply.error().message();
        return false;
    }
    
    qDebug() << "Toggled source mute:" << !currentMute;
    showOSD(currentMute ? "AudioMicMuteOff" : "AudioMicMuteOn");
    
    return true;
}

bool AudioController::changeSinkVolume(bool raised)
{
    if (!m_audioInterface || !m_audioInterface->isValid()) {
        qWarning() << "Audio interface not available";
        return false;
    }
    
    // 获取默认 Sink 路径
    QString sinkPathStr = getDefaultSinkPath();
    if (sinkPathStr.isEmpty()) {
        return false;
    }
    
    // 创建 Sink 接口
    QDBusInterface sinkInterface(
        "org.deepin.dde.Audio1",
        sinkPathStr,
        "org.deepin.dde.Audio1.Sink",
        QDBusConnection::sessionBus()
    );
    
    // 获取当前音量
    QVariant volumeVariant = sinkInterface.property("Volume");
    if (!volumeVariant.isValid()) {
        qWarning() << "Failed to get volume property";
        return false;
    }
    
    double currentVolume = volumeVariant.toDouble();
    double step = 0.05;
    double newVolume = currentVolume + (raised ? step : -step);
    
    // 限制音量范围
    if (newVolume < 0.0) newVolume = 0.0;
    if (newVolume > 1.5) newVolume = 1.5;
    
    // 如果当前是静音状态，取消静音
    QVariant muteVariant = sinkInterface.property("Mute");
    if (muteVariant.isValid() && muteVariant.toBool()) {
        sinkInterface.call("SetMute", false);
    }
    
    // 设置新音量 (value, isPlay)
    QDBusReply<void> reply = sinkInterface.call("SetVolume", newVolume, true);
    if (!reply.isValid()) {
        qWarning() << "Failed to set volume:" << reply.error().message();
        return false;
    }
    
    qDebug() << "Changed sink volume:" << currentVolume << "->" << newVolume;
    showOSD(raised ? "AudioUp" : "AudioDown");
    
    return true;
}

void AudioController::showOSD(const QString &signal)
{
    // 显示 OSD
    QDBusInterface osdInterface(
        "org.deepin.dde.Osd1",
        "/org/deepin/dde/shell/osd",
        "org.deepin.dde.shell.osd",
        QDBusConnection::sessionBus()
    );
    
    if (osdInterface.isValid()) {
        osdInterface.call("ShowOSD", signal);
    } else {
        qWarning() << "Failed to connect to OSD interface";
    }
}

QString AudioController::getDefaultSinkPath()
{
    QVariant sinkVariant = m_audioInterface->property("DefaultSink");
    if (!sinkVariant.isValid()) {
        qWarning() << "Failed to get DefaultSink property";
        return QString();
    }
    
    QDBusObjectPath sinkPath = sinkVariant.value<QDBusObjectPath>();
    if (sinkPath.path().isEmpty()) {
        qWarning() << "DefaultSink path is empty";
        return QString();
    }
    
    return sinkPath.path();
}

QString AudioController::getDefaultSourcePath()
{
    QVariant sourceVariant = m_audioInterface->property("DefaultSource");
    if (!sourceVariant.isValid()) {
        qWarning() << "Failed to get DefaultSource property";
        return QString();
    }
    
    QDBusObjectPath sourcePath = sourceVariant.value<QDBusObjectPath>();
    if (sourcePath.path().isEmpty()) {
        qWarning() << "DefaultSource path is empty";
        return QString();
    }
    
    return sourcePath.path();
}
