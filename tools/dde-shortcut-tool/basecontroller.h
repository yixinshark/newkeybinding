#ifndef BASECONTROLLER_H
#define BASECONTROLLER_H

#include <QObject>
#include <QString>
#include <QStringList>

/**
 * @brief 控制器抽象基类
 * 
 * 所有快捷键工具控制器都必须继承此类并实现相关接口。
 * 这样可以通过统一的接口进行命令分发。
 */
class BaseController : public QObject
{
    Q_OBJECT

public:
    explicit BaseController(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~BaseController() = default;

    /**
     * @brief 获取控制器名称（子命令名称）
     * @return 如 "audio"、"display"、"power" 等
     */
    virtual QString name() const = 0;

    /**
     * @brief 获取支持的动作列表
     * @return 动作名称列表，如 ["mute-toggle", "volume-up", "volume-down"]
     */
    virtual QStringList supportedActions() const = 0;

    /**
     * @brief 执行指定动作
     * @param action 动作名称
     * @return 执行成功返回 true，否则返回 false
     */
    virtual bool execute(const QString &action) = 0;

    /**
     * @brief 获取动作的帮助说明
     * @param action 动作名称
     * @return 帮助说明文本
     */
    virtual QString actionHelp(const QString &action) const { 
        Q_UNUSED(action);
        return QString(); 
    }
};

#endif // BASECONTROLLER_H
