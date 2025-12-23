#ifndef COMMANDPARSER_H
#define COMMANDPARSER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>

class BaseController;

/**
 * @brief 命令行解析器
 * 
 * 解析命令行参数并分发到对应的控制器执行。
 * 
 * 使用示例:
 *   dde-shortcut-tool audio mute-toggle
 *   dde-shortcut-tool display brightness-up
 *   dde-shortcut-tool --help
 *   dde-shortcut-tool audio --help
 */
class CommandParser : public QObject
{
    Q_OBJECT

public:
    explicit CommandParser(QObject *parent = nullptr);
    ~CommandParser();

    /**
     * @brief 注册控制器
     * @param controller 控制器实例，所有权转移给 CommandParser
     */
    void registerController(BaseController *controller);

    /**
     * @brief 解析并执行命令
     * @param argc 参数数量
     * @param argv 参数数组
     * @return 执行成功返回 0，失败返回非零错误码
     */
    int run(int argc, char *argv[]);

    /**
     * @brief 打印帮助信息
     */
    void printHelp();

    /**
     * @brief 打印指定控制器的帮助信息
     * @param controllerName 控制器名称
     */
    void printControllerHelp(const QString &controllerName);

private:
    QMap<QString, BaseController*> m_controllers;
};

#endif // COMMANDPARSER_H
