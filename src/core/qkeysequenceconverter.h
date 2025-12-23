#pragma once

#include <QString>
#include <QKeySequence>
#include <QKeyCombination>

/**
 * 快捷键格式转换工具
 * 用于在不同格式之间转换：
 * - QKeySequence格式 (用于Wayland协议)
 * - XKB格式 (X11标准)
 * - Qt内部格式
 */
class QKeySequenceConverter
{
public:
    /**
     * 将XKB格式转换为QKeySequence格式
     * 例如: "<Control><Alt>T" -> "Ctrl+Alt+T"
     *       "Super_R" -> "Meta"
     *       "XF86AudioMute" -> "VolumeMute"
     */
    static QString xkbToQKeySequence(const QString &xkbString);
    
    /**
     * 将QKeySequence格式转换为XKB格式
     * 例如: "Ctrl+Alt+T" -> "<Control><Alt>T"
     *       "Meta" -> "Super_L"
     */
    static QString qKeySequenceToXkb(const QString &qksString);
    
    /**
     * 将标准名称字符串转换为 QKeySequence 对象
     * 强制使用 PortableText 格式进行解析，确保 "Volume Mute" 等名称被正确识别
     */
    static QKeySequence toQKeySequence(const QString &standardName);

    /**
     * 将Qt按键和修饰键转换为QKeySequence标准字符串
     * 注意：使用Qt源码中定义的标准名称 (如 "Volume Mute", "Page Up")
     * 这种格式是Wayland协议 bind_key 要求的格式
     */
    static QString toQKeySequenceString(Qt::Key key, Qt::KeyboardModifiers modifiers);
    
    /**
     * 将QKeyCombination转换为QKeySequence字符串
     */
    static QString toQKeySequenceString(const QKeyCombination &combination);
    
    /**
     * 检查按键是否是多媒体功能键
     * 这些键在QKeySequence中有特殊表示
     */
    static bool isMultimediaKey(Qt::Key key);
    
    /**
     * 将多媒体键转换为QKeySequence支持的名称
     * 例如: Qt::Key_VolumeMute -> "VolumeMute"
     */
    static QString multimediaKeyToQKeySequenceName(Qt::Key key);
    
    /**
     * 将XKB多媒体键名转换为QKeySequence名称
     * 例如: "XF86AudioMute" -> "VolumeMute"
     */
    static QString xkbMultimediaToQKeySequence(const QString &xkbName);
};
