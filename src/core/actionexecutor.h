#pragma once

#include "shortcutconfig.h"

#include <QObject>

class ActionExecutor : public QObject
{
    Q_OBJECT
public:
    explicit ActionExecutor(QObject *parent = nullptr);
    
    void execute(const BaseConfig &config);

private:
    void runCommand(const QStringList &cmd);
    void runApp(const QString &appId);
};
