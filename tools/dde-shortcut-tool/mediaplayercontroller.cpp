#include "mediaplayercontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>
#include <QDBusConnectionInterface>

MediaPlayerController::MediaPlayerController(QObject *parent) 
    : BaseController(parent)
{
}

MediaPlayerController::~MediaPlayerController()
{
}

QStringList MediaPlayerController::supportedActions() const
{
    return QStringList{
        "play",
        "play-pause",
        "pause",
        "stop",
        "previous",
        "next",
        "rewind",
        "forward"
    };
}

bool MediaPlayerController::execute(const QString &action)
{
    QString playerService = getActivePlayer();
    if (playerService.isEmpty()) {
        qDebug() << "No active media player found";
        return false;
    }
    
    QDBusInterface playerInterface(
        playerService,
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        QDBusConnection::sessionBus()
    );
    
    if (!playerInterface.isValid()) {
        qWarning() << "Failed to connect to media player:" << playerInterface.lastError().message();
        return false;
    }
    
    qDebug() << "[HandlerAction] active player dest name:" << playerService;
    
    if (action == "play" || action == "play-pause") {
        return callPlayerMethod(playerInterface, "PlayPause");
    } else if (action == "pause") {
        return callPlayerMethod(playerInterface, "Pause");
    } else if (action == "stop") {
        return callPlayerMethod(playerInterface, "Stop");
    } else if (action == "previous") {
        return previousTrack(playerInterface);
    } else if (action == "next") {
        return nextTrack(playerInterface);
    } else if (action == "rewind") {
        return rewindPlayer(playerInterface);
    } else if (action == "forward") {
        return forwardPlayer(playerInterface);
    }
    
    qWarning() << "Unknown media action:" << action;
    return false;
}

QString MediaPlayerController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"play", "Play or toggle play/pause"},
        {"play-pause", "Toggle play/pause"},
        {"pause", "Pause playback"},
        {"stop", "Stop playback"},
        {"previous", "Go to previous track"},
        {"next", "Go to next track"},
        {"rewind", "Rewind 5 seconds"},
        {"forward", "Forward 5 seconds"}
    };
    return helpMap.value(action);
}

QString MediaPlayerController::getActivePlayer()
{
    // 获取所有 MPRIS2 服务
    QDBusConnectionInterface *interface = QDBusConnection::sessionBus().interface();
    if (!interface) {
        return QString();
    }
    
    QDBusReply<QStringList> reply = interface->registeredServiceNames();
    if (!reply.isValid()) {
        return QString();
    }
    
    QStringList services = reply.value();
    QStringList mprisServices;
    
    // 过滤出 MPRIS2 服务（Go版本使用 org.mpris.MediaPlayer2 前缀）
    for (const QString &service : services) {
        if (service.startsWith("org.mpris.MediaPlayer2")) {
            mprisServices.append(service);
        }
    }
    
    int length = mprisServices.size();
    if (length == 0) {
        return QString();
    }
    
    qDebug() << "Found" << length << "MPRIS players:" << mprisServices;
    
    // Go版本的选择逻辑
    for (const QString &service : mprisServices) {
        QDBusInterface playerInterface(
            service,
            "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player",
            QDBusConnection::sessionBus()
        );
        
        if (!playerInterface.isValid()) {
            continue;
        }
        
        // 如果只有一个播放器，直接返回
        if (length == 1) {
            qDebug() << "Using single player:" << service;
            return service;
        }
        
        // 如果有两个播放器且其中一个是VLC，优先选择VLC
        if (length == 2 && service.contains("vlc", Qt::CaseInsensitive)) {
            qDebug() << "Using VLC player:" << service;
            return service;
        }
        
        // 查找正在播放的播放器
        QString status = getPlaybackStatus(playerInterface);
        if (status == "Playing") {
            m_prevPlayer = service;
            qDebug() << "Found playing player:" << service;
            return service;
        }
        
        // 如果是上次使用的播放器
        if (m_prevPlayer == service) {
            qDebug() << "Using previous player:" << service;
            return service;
        }
    }
    
    // 默认返回第一个
    qDebug() << "Using first available player:" << mprisServices.first();
    return mprisServices.first();
}

bool MediaPlayerController::callPlayerMethod(QDBusInterface &interface, const QString &method)
{
    QDBusReply<void> reply = interface.call(method);
    if (!reply.isValid()) {
        qWarning() << "Failed to call" << method << ":" << reply.error().message();
        return false;
    }
    
    qDebug() << "Called media player method:" << method;
    return true;
}

bool MediaPlayerController::seekPlayer(QDBusInterface &interface, qint64 offset)
{
    QDBusReply<void> reply = interface.call("Seek", offset);
    if (!reply.isValid()) {
        qWarning() << "Failed to seek:" << reply.error().message();
        return false;
    }
    
    qDebug() << "Seeked media player:" << offset;
    return true;
}

bool MediaPlayerController::previousTrack(QDBusInterface &interface)
{
    // Go版本逻辑：Previous() + Play()，如果Previous失败则直接返回
    QDBusReply<void> reply = interface.call("Previous");
    if (!reply.isValid()) {
        qWarning() << "Failed to call Previous:" << reply.error().message();
        return false;
    }
    qDebug() << "Called media player method: Previous";
    
    return callPlayerMethod(interface, "Play");
}

bool MediaPlayerController::nextTrack(QDBusInterface &interface)
{
    // Go版本逻辑：Next() + Play()，如果Next失败则直接返回
    QDBusReply<void> reply = interface.call("Next");
    if (!reply.isValid()) {
        qWarning() << "Failed to call Next:" << reply.error().message();
        return false;
    }
    qDebug() << "Called media player method: Next";
    
    return callPlayerMethod(interface, "Play");
}

bool MediaPlayerController::rewindPlayer(QDBusInterface &interface)
{
    // Go版本逻辑：检查当前位置，计算偏移量
    const qint64 playerDelta = 5000 * 1000; // 5秒，微秒单位
    
    // 获取当前位置
    QVariant posVariant = interface.property("Position");
    if (!posVariant.isValid()) {
        qWarning() << "Failed to get current position";
        return false;
    }
    
    qint64 currentPos = posVariant.toLongLong();
    qint64 offset = 0;
    
    // Go版本逻辑：只有当 pos-playerDelta > 0 时才设置负偏移
    if (currentPos - playerDelta > 0) {
        offset = -playerDelta;
    }
    // 注意：Go版本中如果 pos-playerDelta <= 0，offset保持为0（不偏移）
    
    if (offset != 0) {
        if (!seekPlayer(interface, offset)) {
            return false;
        }
    }
    
    // 检查播放状态，如果不是Playing则播放
    QString status = getPlaybackStatus(interface);
    if (status.isEmpty()) {
        qWarning() << "Failed to get playback status";
        return false;
    }
    
    if (status != "Playing") {
        return callPlayerMethod(interface, "PlayPause");
    }
    
    return true;
}

bool MediaPlayerController::forwardPlayer(QDBusInterface &interface)
{
    // Go版本逻辑：直接Seek前进
    const qint64 playerDelta = 5000 * 1000; // 5秒，微秒单位
    
    if (!seekPlayer(interface, playerDelta)) {
        return false;
    }
    
    // 检查播放状态，如果不是Playing则播放
    QString status = getPlaybackStatus(interface);
    if (status.isEmpty()) {
        qWarning() << "Failed to get playback status";
        return false;
    }
    
    if (status != "Playing") {
        return callPlayerMethod(interface, "PlayPause");
    }
    
    return true;
}

QString MediaPlayerController::getPlaybackStatus(QDBusInterface &interface)
{
    QVariant statusVariant = interface.property("PlaybackStatus");
    if (statusVariant.isValid()) {
        return statusVariant.toString();
    }
    return QString();
}
