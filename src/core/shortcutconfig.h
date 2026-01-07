#pragma once

#include <QString>
#include <QStringList>

enum class TriggerType {
    Command = 1,
    App,
    Action
};

enum Category {
    System = 1,
    App,
    Custom
};

// 基础配置信息
struct BaseConfig
{
    QString appId;          // 应用程序 ID
    QString subPath;        // DConfig subPath (e.g. [appId].shortcut.xxx)
    QString displayName;    // 本地化名称
    int category;           // 1: System, 2: App, 3: Custom
    bool enabled;
    bool modifiable;
    int triggerType;        // 1: Command, 2: App, 3: Action
    QStringList triggerValue; // Command args, AppID, or Action Enum Value (as string list)

    QString getId() const { return subPath; }
};

// 键盘快捷键配置
struct KeyConfig : public BaseConfig
{
    QStringList hotkeys;    // 按键组合列表

    bool isValid() const { return enabled && !appId.isEmpty() && !displayName.isEmpty() && !hotkeys.isEmpty(); }
};

enum class GestureType {
    Swipe = 1,
    Hold
};

// 手势快捷键配置
struct GestureConfig : public BaseConfig
{
    int gestureType;        // 1: Swipe, 2: Hold
    int fingerCount;
    int direction;          // 0: None, 1: Down, 2: Left, 3: Up, 4: Right

    bool isValid() const { return enabled && !appId.isEmpty() && !displayName.isEmpty() && gestureType > 0 && fingerCount > 0; }
};
