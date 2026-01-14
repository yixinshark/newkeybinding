#ifndef LOCKKEYCONTROLLER_H
#define LOCKKEYCONTROLLER_H

#include "basecontroller.h"

namespace Dtk {
namespace Core {
class DConfig;
}
}

// Forward declarations for X11
typedef struct xcb_connection_t xcb_connection_t;
typedef struct _XCBKeySymbols xcb_key_symbols_t;
typedef struct xcb_screen_t xcb_screen_t;

/**
 * @brief 锁定键控制器
 * 
 * 处理 CapsLock 和 NumLock 的 OSD 显示
 * 支持 X11 和 Wayland（Wayland 待实现）
 */
class LockKeyController : public BaseController 
{
    Q_OBJECT
public:
    explicit LockKeyController(QObject *parent = nullptr);
    ~LockKeyController() override;
    
    // BaseController interface
    QString name() const override { return "lockkey"; }
    QStringList supportedActions() const override;
    bool execute(const QString &action) override;
    QString actionHelp(const QString &action) const override;

private:
    // CapsLock 处理
    void handleCapsLockOSD();
    
    // NumLock 处理
    void handleNumLockOSD();
    
    // 查询锁定状态 (返回 -1 表示失败, 0 表示关闭, 1 表示打开)
    int queryCapsLockState();
    int queryNumLockState();
    
    // 是否应该显示 CapsLock OSD
    bool shouldShowCapsLockOSD();
    
    // 显示 OSD
    void showOSD(const QString &signal);
    
    // 检测当前会话类型
    bool isWayland() const;
    
    // X11 相关
    void initX11();
    void cleanupX11();

    int queryCapsLockStateX11();
    int queryNumLockStateX11();

    int queryCapsLockStateWayland();
    int queryNumLockStateWayland();
    
private:
    Dtk::Core::DConfig *m_keyboardConfig;
    
    // X11 连接
    xcb_connection_t *m_connection;
    xcb_key_symbols_t *m_keySymbols;
    xcb_screen_t *m_screen;
    
    bool m_isWayland;
};

#endif // LOCKKEYCONTROLLER_H
