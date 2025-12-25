#ifndef POWERCONTROLLER_H
#define POWERCONTROLLER_H

#include "basecontroller.h"

class QDBusInterface;

namespace Dtk {
namespace Core {
class DConfig;
}
}

class PowerController : public BaseController 
{
    Q_OBJECT

public:
    explicit PowerController(QObject *parent = nullptr);
    ~PowerController() override;

    // BaseController interface
    QString name() const override { return "power"; }
    QStringList supportedActions() const override;
    bool execute(const QString &action) override;
    QString actionHelp(const QString &action) const override;
    
    /**
     * @brief 处理电源键按下事件
     */
    void handlePowerButton();
    
    /**
     * @brief 处理系统睡眠事件
     */
    void handleSystemSuspend();
    
    /**
     * @brief 切换性能模式
     */
    void switchPowerMode();

private:
    /**
     * @brief 检查是否使用电池供电
     * @return true 如果使用电池供电
     */
    bool isOnBattery();
    
    /**
     * @brief 获取电源键行为配置
     * @return 电源键行为枚举值
     */
    int getPowerButtonAction();
    
    /**
     * @brief 检查屏幕黑屏锁定配置
     * @return true 如果启用屏幕黑屏锁定
     */
    bool shouldLockOnScreenBlack();
    
    /**
     * @brief 检查睡眠锁定配置
     * @return true 如果启用睡眠锁定
     */
    bool shouldLockOnSleep();
    
    /**
     * @brief 执行系统关机
     */
    void systemShutdown();
    
    /**
     * @brief 执行系统睡眠
     */
    void systemSuspend();
    
    /**
     * @brief 执行系统休眠
     */
    void systemHibernate();
    
    /**
     * @brief 关闭屏幕
     */
    void systemTurnOffScreen();
    
    /**
     * @brief 显示关机界面
     */
    void showShutdownUI();
    
    /**
     * @brief 执行系统锁定
     */
    void systemLock();

    void systemAway();

    QDBusInterface *m_powerInterface;
    QDBusInterface *m_sessionInterface;
    Dtk::Core::DConfig *m_powerConfig;
};

#endif // POWERCONTROLLER_H