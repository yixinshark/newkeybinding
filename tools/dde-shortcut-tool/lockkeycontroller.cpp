#include "lockkeycontroller.h"

#include <QDebug>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>

#include <DConfig>

// X11 headers
#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

#define XK_MISCELLANY
#include <X11/keysymdef.h>

DCORE_USE_NAMESPACE

LockKeyController::LockKeyController(QObject *parent) 
    : BaseController(parent)
    , m_keyboardConfig(nullptr)
    , m_connection(nullptr)
    , m_keySymbols(nullptr)
    , m_screen(nullptr)
    , m_isWayland(false)
{
    // 检测会话类型
    m_isWayland = isWayland();
    
    // 初始化键盘配置
    m_keyboardConfig = DConfig::create("org.deepin.dde.daemon", 
                                        "org.deepin.dde.daemon.keyboard", 
                                        "", this);
    if (!m_keyboardConfig || !m_keyboardConfig->isValid()) {
        qWarning() << "Keyboard config not available";
    }
    
    // 初始化 X11 连接（如果不是 Wayland）
    if (!m_isWayland) {
        initX11();
    }
}

LockKeyController::~LockKeyController()
{
    cleanupX11();
}

bool LockKeyController::isWayland() const
{
    QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    return sessionType.toLower() == "wayland";
}

void LockKeyController::initX11()
{
    m_connection = xcb_connect(nullptr, nullptr);
    if (xcb_connection_has_error(m_connection)) {
        qWarning() << "Failed to connect to X11 server";
        m_connection = nullptr;
        return;
    }
    
    const xcb_setup_t *setup = xcb_get_setup(m_connection);
    xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
    m_screen = iter.data;
    
    m_keySymbols = xcb_key_symbols_alloc(m_connection);
}

void LockKeyController::cleanupX11()
{
    if (m_keySymbols) {
        xcb_key_symbols_free(m_keySymbols);
        m_keySymbols = nullptr;
    }
    if (m_connection) {
        xcb_disconnect(m_connection);
        m_connection = nullptr;
    }
}

QStringList LockKeyController::supportedActions() const
{
    return QStringList{
        "capslock",
        "numlock"
    };
}

bool LockKeyController::execute(const QString &action)
{
    if (action == "capslock") {
        handleCapsLockOSD();
        return true;
    } else if (action == "numlock") {
        handleNumLockOSD();
        return true;
    }
    
    qWarning() << "Unknown lockkey action:" << action;
    return false;
}

QString LockKeyController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"capslock", "Show CapsLock OSD based on current state"},
        {"numlock", "Show NumLock OSD based on current state"}
    };
    return helpMap.value(action);
}

void LockKeyController::handleCapsLockOSD()
{
    if (!shouldShowCapsLockOSD()) {
        qDebug() << "CapsLock OSD disabled";
        return;
    }
    
    int state = queryCapsLockState();
    if (state < 0) {
        qWarning() << "Failed to query CapsLock state";
        return;
    }
    
    if (state == 1) { // CapsLock On
        showOSD("CapsLockOn");
    } else { // CapsLock Off
        showOSD("CapsLockOff");
    }
}

void LockKeyController::handleNumLockOSD()
{
    int state = queryNumLockState();
    if (state < 0) {
        qWarning() << "Failed to query NumLock state";
        return;
    }
    
    // Check if we should save the state
    bool shouldSave = false;
    if (m_keyboardConfig && m_keyboardConfig->isValid()) {
        QVariant saveValue = m_keyboardConfig->value("saveNumlockState");
        shouldSave = saveValue.toBool();
    }
    
    if (state == 1) { // NumLock On
        if (shouldSave && m_keyboardConfig) {
            m_keyboardConfig->setValue("numlockState", 1);
        }
        showOSD("NumLockOn");
    } else { // NumLock Off
        if (shouldSave && m_keyboardConfig) {
            m_keyboardConfig->setValue("numlockState", 0);
        }
        showOSD("NumLockOff");
    }
}

int LockKeyController::queryCapsLockState()
{
    if (m_isWayland) {
        return queryLockStateWayland(true);
    } else {
        return queryLockStateX11(true);
    }
}

int LockKeyController::queryNumLockState()
{
    if (m_isWayland) {
        return queryLockStateWayland(false);
    } else {
        return queryLockStateX11(false);
    }
}

bool LockKeyController::shouldShowCapsLockOSD()
{
    if (!m_keyboardConfig || !m_keyboardConfig->isValid()) {
        return true; // 默认显示
    }
    
    QVariant showValue = m_keyboardConfig->value("capslockToggle");
    return showValue.toBool();
}

void LockKeyController::showOSD(const QString &signal)
{
    QDBusConnection sessionBus = QDBusConnection::sessionBus();
    if (!sessionBus.isConnected()) {
        qWarning() << "Failed to connect to session bus for OSD";
        return;
    }
    
    QDBusMessage call = QDBusMessage::createMethodCall(
        "org.deepin.dde.Osd1",
        "/org/deepin/dde/shell/osd",
        "org.deepin.dde.shell.osd",
        "ShowOSD"
    );
    call.setArguments(QVariantList() << signal);
    
    // Async call to avoid blocking
    sessionBus.asyncCall(call);
    
    qDebug() << "ShowOSD:" << signal;
}

int LockKeyController::queryLockStateX11(bool isCapsLock)
{
    if (!m_connection) {
        qWarning() << "X11 connection not available";
        return -1;
    }
    
    // Query pointer to get modifier state
    xcb_query_pointer_cookie_t cookie = xcb_query_pointer(m_connection, m_screen->root);
    xcb_query_pointer_reply_t *reply = xcb_query_pointer_reply(m_connection, cookie, nullptr);
    
    if (!reply) {
        qWarning() << "Failed to query pointer for modifier state";
        return -1;
    }
    
    bool state;
    if (isCapsLock) {
        // CapsLock is Lock modifier
        state = (reply->mask & XCB_MOD_MASK_LOCK) != 0;
    } else {
        // NumLock is typically Mod2
        state = (reply->mask & XCB_MOD_MASK_2) != 0;
    }
    
    free(reply);
    return state ? 1 : 0;
}

int LockKeyController::queryLockStateWayland(bool isCapsLock)
{
    // TODO: Wayland implementation
    // Wayland 下通常无法直接查询键盘锁定状态（安全限制）
    // 可能需要：
    // 1. 通过 compositor 提供的特定协议
    // 2. 通过 libinput 事件
    // 3. 通过 /sys/class/leds/ 读取状态
    
    Q_UNUSED(isCapsLock);
    qWarning() << "Wayland lock state query not implemented yet";
    
    // 尝试从 /sys/class/leds/ 读取（作为后备方案）
    // 这在某些系统上可能有效
    QString ledName = isCapsLock ? "input*::capslock" : "input*::numlock";
    // TODO: 实现通过 sysfs 读取 LED 状态
    
    return -1;
}
