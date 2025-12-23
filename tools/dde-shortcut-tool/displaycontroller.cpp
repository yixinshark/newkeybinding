#include "displaycontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>
#include <QProcess>
#include <QSysInfo>

#include <DConfig>
#include <qlogging.h>
#include <QThread>

DCORE_USE_NAMESPACE

DisplayController::DisplayController(QObject *parent) 
    : BaseController(parent)
    , m_displayInterface(nullptr)
{
    // 连接到Display1服务
    m_displayInterface = new QDBusInterface(
        "org.deepin.dde.Display1",
        "/org/deepin/dde/Display1",
        "org.deepin.dde.Display1",
        QDBusConnection::sessionBus(),
        this
    );
    
    if (!m_displayInterface->isValid()) {
        qWarning() << "Failed to connect to Display1 service:" 
                   << m_displayInterface->lastError().message();
    }
}

DisplayController::~DisplayController()
{
    if (m_displayInterface) {
        delete m_displayInterface;
    }
}

QStringList DisplayController::supportedActions() const
{
    return QStringList{
        "brightness-up",
        "brightness-down",
        "switch-mode",
        "turn-off-screen"
    };
}

bool DisplayController::execute(const QString &action)
{
    if (action == "brightness-up") {
        return changeBrightness(true);
    } else if (action == "brightness-down") {
        return changeBrightness(false);
    } else if (action == "switch-mode") {
        return switchDisplayMode();
    } else if (action == "turn-off-screen") {
        return turnOffScreen();
    }
    
    qWarning() << "Unknown display action:" << action;
    return false;
}

QString DisplayController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"brightness-up", "Increase display brightness"},
        {"brightness-down", "Decrease display brightness"},
        {"switch-mode", "Switch display mode (mirror/extend)"},
        {"turn-off-screen", "Turn off display screen"}
    };
    return helpMap.value(action);
}

bool DisplayController::changeBrightness(bool raised)
{
    if (!m_displayInterface || !m_displayInterface->isValid()) {
        qWarning() << "Display interface not available";
        return false;
    }

    auto *powerConfig = DConfig::create("org.deepin.dde.daemon", "org.deepin.dde.daemon.power", "", this);
    if (!powerConfig->isValid()) {
        qWarning() << "daemon power config is not valid";
        return false;
    }

    // 检查环境光自动调节是否启用，如果启用则先禁用
    QVariant autoAdjustValue = powerConfig->value("ambientLightAdjustBrightness");
    if (autoAdjustValue.toBool()) {
        powerConfig->setValue("ambientLightAdjustBrightness", false);
        qDebug() << "Disabled ambient light auto brightness adjustment";
    }

    // 直接调用 Display1 的 ChangeBrightness 方法
    QDBusReply<void> reply = m_displayInterface->call("ChangeBrightness", raised);
    if (!reply.isValid()) {
        qWarning() << "Failed to change brightness:" << reply.error().message();
        return false;
    }
    
    qDebug() << "Changed brightness:" << (raised ? "up" : "down");
    showOSD(raised ? "BrightnessUp" : "BrightnessDown");

    powerConfig->deleteLater();
    
    return true;
}

bool DisplayController::switchDisplayMode()
{
    if (!m_displayInterface || !m_displayInterface->isValid()) {
        qWarning() << "Display interface not available";
        return false;
    }
    
    // 检查是否有多个显示器
    QDBusReply<QStringList> displayListReply = m_displayInterface->call("ListOutputNames");
    if (!displayListReply.isValid()) {
        qWarning() << "Failed to get display list:" << displayListReply.error().message();
        return false;
    }
    
    QStringList displayList = displayListReply.value();
    if (displayList.size() > 1) {
        showOSD("SwitchMonitors");
        qDebug() << "Switched display mode for" << displayList.size() << "displays";
        return true;
    } else {
        qDebug() << "Only one display available, no switch needed";
        return false;
    }
}

bool DisplayController::turnOffScreen()
{
    qDebug() << "Turning off screen";

    QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    if (sessionType == "wayland") {
        qWarning() << "turn-off-screen via xset is not supported on Wayland";
        // TODO: Implement Wayland specific screen off if needed (e.g. via compositor DBus)
        return false;
    }

    // User suggested: sleep 0.5; xset dpms force off
    // sleep 0.5 is to avoid immediate wake up from the key release event
    QThread::msleep(500);
    return QProcess::startDetached("xset", {"dpms", "force", "off"});
}

void DisplayController::showOSD(const QString &signal)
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
