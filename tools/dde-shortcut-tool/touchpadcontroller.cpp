#include "touchpadcontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>

TouchPadController::TouchPadController(QObject *parent) 
    : BaseController(parent)
    , m_touchpadInterface(nullptr)
{
    // Connect to touchpad service - using same path and interface as Go version
    m_touchpadInterface = new QDBusInterface(
        "org.deepin.dde.InputDevices1",
        "/org/deepin/dde/InputDevice1/TouchPad",
        "org.deepin.dde.InputDevice1.TouchPad",
        QDBusConnection::sessionBus(),
        this
    );
    
    if (!m_touchpadInterface->isValid()) {
        qWarning() << "Failed to connect to TouchPad service:" 
                   << m_touchpadInterface->lastError().message();
    }
}

TouchPadController::~TouchPadController()
{
    if (m_touchpadInterface) {
        delete m_touchpadInterface;
    }
}

QStringList TouchPadController::supportedActions() const
{
    return QStringList{
        "toggle",
        "on",
        "off"
    };
}

bool TouchPadController::execute(const QString &action, const QStringList &args)
{
    Q_UNUSED(args);
    
    if (action == "toggle") {
        return toggle();
    } else if (action == "on") {
        return setEnabled(true);
    } else if (action == "off") {
        return setEnabled(false);
    }
    
    qWarning() << "Unknown touchpad action:" << action;
    return false;
}

QString TouchPadController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"toggle", "Toggle touchpad on/off"},
        {"on", "Enable touchpad"},
        {"off", "Disable touchpad"}
    };
    return helpMap.value(action);
}

bool TouchPadController::toggle()
{
    if (!m_touchpadInterface || !m_touchpadInterface->isValid()) {
        qDebug() << "Touchpad interface not available";
        return false;
    }
    
    // Go版本逻辑：首先检查touchpad是否存在
    QVariant existVariant = m_touchpadInterface->property("Exist");
    if (!existVariant.isValid()) {
        qWarning() << "Failed to get touchpad exist state";
        return false;
    }
    
    bool exist = existVariant.toBool();
    if (!exist) {
        qDebug() << "Touchpad does not exist";
        return true; // Go版本返回nil（成功），这里返回true
    }
    
    // Go版本逻辑：检查是否启用HandleTouchPadToggle配置
    // 注意：这里暂时假设配置为true，与Go版本的globalConfig.HandleTouchPadToggle对应
    bool handleTouchPadToggle = true; // TODO: 从配置文件读取
    
    if (handleTouchPadToggle) {
        // 获取当前状态，使用Go版本的属性名TPadEnable
        QVariant enabledVariant = m_touchpadInterface->property("TPadEnable");
        if (!enabledVariant.isValid()) {
            qWarning() << "Failed to get touchpad TPadEnable state";
            return false;
        }
        
        bool currentEnabled = enabledVariant.toBool();
        
        // 设置新状态
        bool success = m_touchpadInterface->setProperty("TPadEnable", !currentEnabled);
        if (!success) {
            qWarning() << "Failed to set touchpad TPadEnable state";
            return false;
        }
        
        qDebug() << "Toggled touchpad TPadEnable from" << currentEnabled << "to" << !currentEnabled;
    }
    
    // Go版本逻辑：toggle总是显示TouchpadToggle OSD
    showOSD("TouchpadToggle");
    
    return true;
}

bool TouchPadController::setEnabled(bool enabled)
{
    if (!m_touchpadInterface || !m_touchpadInterface->isValid()) {
        qDebug() << "Touchpad interface not available";
        return false;
    }
    
    // Go版本逻辑：首先检查touchpad是否存在
    QVariant existVariant = m_touchpadInterface->property("Exist");
    if (!existVariant.isValid()) {
        qWarning() << "Failed to get touchpad exist state";
        return false;
    }
    
    bool exist = existVariant.toBool();
    if (!exist) {
        qDebug() << "Touchpad does not exist";
        return true; // Go版本返回nil（成功），这里返回true
    }
    
    // Go版本逻辑：使用TPadEnable属性设置状态
    bool success = m_touchpadInterface->setProperty("TPadEnable", enabled);
    if (!success) {
        qWarning() << "Failed to set touchpad TPadEnable state";
        return false;
    }
    
    qDebug() << "Set touchpad TPadEnable:" << enabled;
    
    // Go版本逻辑：显示对应的OSD
    QString osd = enabled ? "TouchpadOn" : "TouchpadOff";
    showOSD(osd);
    
    return true;
}

void TouchPadController::showOSD(const QString &signal)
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
