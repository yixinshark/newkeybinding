#include "kbdlightcontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QIODevice>

KbdLightController::KbdLightController(QObject *parent) 
    : BaseController(parent)
    , m_backlightInterface(nullptr)
{
    // 连接到背光服务
    m_backlightInterface = new QDBusInterface(
        "org.deepin.dde.BacklightHelper1",
        "/org/deepin/dde/BacklightHelper1",
        "org.deepin.dde.BacklightHelper1",
        QDBusConnection::systemBus(),
        this
    );
    
    if (!m_backlightInterface->isValid()) {
        qWarning() << "Failed to connect to Backlight service for keyboard:" 
                   << m_backlightInterface->lastError().message();
    }
}

KbdLightController::~KbdLightController()
{
    if (m_backlightInterface) {
        delete m_backlightInterface;
    }
}

QStringList KbdLightController::supportedActions() const
{
    return QStringList{
        "toggle",
        "brightness-up",
        "brightness-down"
    };
}

bool KbdLightController::execute(const QString &action, const QStringList &args)
{
    Q_UNUSED(args);
    
    if (action == "toggle") {
        return toggle();
    } else if (action == "brightness-up") {
        return changeBrightness(true);
    } else if (action == "brightness-down") {
        return changeBrightness(false);
    }
    
    qWarning() << "Unknown keyboard light action:" << action;
    return false;
}

QString KbdLightController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"toggle", "Toggle keyboard backlight on/off"},
        {"brightness-up", "Increase keyboard backlight brightness"},
        {"brightness-down", "Decrease keyboard backlight brightness"}
    };
    return helpMap.value(action);
}

bool KbdLightController::toggle()
{
    if (!m_backlightInterface || !m_backlightInterface->isValid()) {
        qDebug() << "Keyboard backlight not available";
        return false;
    }
    
    // 获取键盘背光控制器信息
    QString controllerName;
    int maxBrightness;
    if (!getKbdController(controllerName, maxBrightness)) {
        qDebug() << "Keyboard backlight controller not found";
        return false;
    }
    
    // 获取当前亮度（从sysfs读取）
    QFile brightnessFile(QString("/sys/class/leds/%1/brightness").arg(controllerName));
    if (!brightnessFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to read keyboard brightness file";
        return false;
    }
    
    QString brightnessStr = brightnessFile.readAll().trimmed();
    int currentBrightness = brightnessStr.toInt();
    
    // 如果当前是关闭的，打开到最大；否则关闭
    int newBrightness = (currentBrightness == 0) ? maxBrightness : 0;
    
    // 使用Go版本相同的参数格式：SetBrightness(type, name, value)
    QDBusReply<void> setReply = m_backlightInterface->call("SetBrightness", static_cast<uchar>(2), controllerName, static_cast<qint32>(newBrightness));
    if (!setReply.isValid()) {
        qWarning() << "Failed to set keyboard brightness:" << setReply.error().message();
        return false;
    }
    
    qDebug() << "Toggled keyboard backlight:" << currentBrightness << "->" << newBrightness;
    return true;
}

bool KbdLightController::changeBrightness(bool raised)
{
    if (!m_backlightInterface || !m_backlightInterface->isValid()) {
        qDebug() << "Keyboard backlight not available";
        return false;
    }
    
    // 获取键盘背光控制器信息
    QString controllerName;
    int maxBrightness;
    if (!getKbdController(controllerName, maxBrightness)) {
        qDebug() << "Keyboard backlight controller not found";
        return false;
    }
    
    // 获取当前亮度（从sysfs读取）
    QFile brightnessFile(QString("/sys/class/leds/%1/brightness").arg(controllerName));
    if (!brightnessFile.open(QIODevice::ReadOnly)) {
        qDebug() << "Failed to read keyboard brightness file";
        return false;
    }
    
    QString brightnessStr = brightnessFile.readAll().trimmed();
    int currentBrightness = brightnessStr.toInt();
    
    // 计算步进值（与Go版本相同的算法）
    static int kbdBacklightStep = 0;
    if (kbdBacklightStep == 0) {
        int tmp = maxBrightness / 10;
        if (tmp == 0) {
            tmp = 1;
        }
        // 4舍5入
        if (static_cast<double>(maxBrightness) / 10 < static_cast<double>(tmp) + 0.5) {
            kbdBacklightStep = tmp;
        } else {
            kbdBacklightStep = tmp + 1;
        }
    }
    
    qDebug() << "Keyboard backlight info: current=" << currentBrightness 
             << "max=" << maxBrightness << "step=" << kbdBacklightStep;
    
    int newBrightness = currentBrightness + (raised ? kbdBacklightStep : -kbdBacklightStep);
    
    // 限制范围
    if (newBrightness < 0) newBrightness = 0;
    if (newBrightness > maxBrightness) newBrightness = maxBrightness;
    
    qDebug() << "Will set keyboard backlight to:" << newBrightness;
    
    // 使用Go版本相同的参数格式：SetBrightness(type, name, value)
    QDBusReply<void> setReply = m_backlightInterface->call("SetBrightness", static_cast<uchar>(2), controllerName, static_cast<qint32>(newBrightness));
    if (!setReply.isValid()) {
        qWarning() << "Failed to set keyboard brightness:" << setReply.error().message();
        return false;
    }
    
    qDebug() << "Changed keyboard brightness:" << currentBrightness << "->" << newBrightness;
    return true;
}

bool KbdLightController::getKbdController(QString &controllerName, int &maxBrightness)
{
    // 模拟Go版本的本地控制器查找
    // 在实际系统中，应该读取 /sys/class/leds/ 下的键盘背光设备
    QDir ledsDir("/sys/class/leds");
    if (!ledsDir.exists()) {
        qDebug() << "No LEDs directory found";
        return false;
    }
    
    // 查找键盘背光设备（通常包含 "kbd_backlight" 等关键字）
    QStringList entries = ledsDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        if (entry.contains("kbd") || entry.contains("keyboard") || 
            entry.contains("backlight") || entry.toLower().contains("kbd_backlight")) {
            controllerName = entry;
            
            // 读取最大亮度
            QFile maxFile(QString("/sys/class/leds/%1/max_brightness").arg(entry));
            if (maxFile.open(QIODevice::ReadOnly)) {
                QString maxStr = maxFile.readAll().trimmed();
                maxBrightness = maxStr.toInt();
                if (maxBrightness > 0) {
                    qDebug() << "Found keyboard controller:" << controllerName << "max brightness:" << maxBrightness;
                    return true;
                }
            }
        }
    }
    
    qDebug() << "No keyboard backlight controllers found";
    return false;
}
