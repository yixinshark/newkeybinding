#include "qkeysequenceconverter.h"

#include <QDebug>
#include <QRegularExpression>
#include <QMap>
#include <QKeySequence>

// 建立Qt按键名称到XKB名称的映射表
// Key: Qt Canonical Name (as returned by QKeySequence::toString(PortableText))
// Value: XKB/X11 Name
static const QMap<QString, QString>& getQtToXkbMap() {
    static QMap<QString, QString> map;
    if (map.isEmpty()) {
        // 多媒体键 (Standard Qt names are spaced)
        map.insert("Volume Mute", "XF86AudioMute");
        map.insert("Volume Down", "XF86AudioLowerVolume");
        map.insert("Volume Up", "XF86AudioRaiseVolume");
        map.insert("Media Play", "XF86AudioPlay");
        map.insert("Media Stop", "XF86AudioStop");
        map.insert("Media Previous", "XF86AudioPrev");
        map.insert("Media Next", "XF86AudioNext");
        map.insert("Media Record", "XF86AudioRecord");
        map.insert("Media Pause", "XF86AudioPause");
        map.insert("Toggle Media Play/Pause", "XF86AudioPlay");
        
        // Brightness & Func
        map.insert("Monitor Brightness Up", "XF86MonBrightnessUp");
        map.insert("Monitor Brightness Down", "XF86MonBrightnessDown");
        map.insert("Keyboard Light On/Off", "XF86KbdLightOnOff");
        map.insert("Keyboard Brightness Up", "XF86KbdBrightnessUp");
        map.insert("Keyboard Brightness Down", "XF86KbdBrightnessDown");

        map.insert("Home Page", "XF86HomePage");
        map.insert("Search", "XF86Search");
        map.insert("Favorites", "XF86Favorites");
        map.insert("Calculator", "XF86Calculator");
        map.insert("Reference", "XF86Reference"); // "Reference"? Wait, standard might be "Launch..."
        map.insert("Launch Mail", "XF86Mail");
        map.insert("Launch Media", "XF86AudioMedia");
        map.insert("Open URL", "XF86OpenURL"); 
        
        // Back/Forward
        map.insert("Back", "XF86Back");
        map.insert("Forward", "XF86Forward");
        map.insert("Stop", "XF86Stop");
        map.insert("Refresh", "XF86Refresh");
        
        // Power
        map.insert("Power Off", "XF86PowerOff");
        map.insert("Wake Up", "XF86WakeUp");
        map.insert("Sleep", "XF86Sleep");
        map.insert("Screensaver", "XF86ScreenSaver");
        
        // Standard Keys with different XKB names
        map.insert("PgUp", "Page_Up");      // Qt: PgUp
        map.insert("PgDown", "Page_Down");  // Qt: PgDown
        map.insert("Del", "Delete");        // Qt: Del
        map.insert("Backspace", "BackSpace");
        map.insert("Esc", "Escape");
        map.insert("Ins", "Insert");        // Qt: Ins
        
        // Modifiers
        // Super/Meta
        map.insert("Meta", "Super_L");
        map.insert("Control", "Control_L");
        map.insert("Alt", "Alt_L"); 
        map.insert("Shift", "Shift_L");
        // Windows/Super is usually Meta in Qt
        map.insert("Super", "Super_L"); 
        
        // Lock keys
        map.insert("CapsLock", "Caps_Lock");
        map.insert("NumLock", "Num_Lock");
    }
    return map;
}

// 反向映射：XKB -> Qt Standard Name
static const QMap<QString, QString>& getXkbToQtMap() {
    static QMap<QString, QString> map;
    if (map.isEmpty()) {
        const auto &qtToXkb = getQtToXkbMap();
        for (auto it = qtToXkb.begin(); it != qtToXkb.end(); ++it) {
             // 简单的反向: XKB -> Qt Name
             if (!map.contains(it.value())) {
                 map.insert(it.value(), it.key());
             }
        }
        
        // 确保特定映射
        map.insert("XF86AudioMute", "Volume Mute");
        map.insert("Page_Up", "PgUp");
        map.insert("Page_Down", "PgDown");
        map.insert("Delete", "Del"); // Prefer Qt "Del"
        map.insert("Insert", "Ins"); // Prefer Qt "Ins"
    }
    return map;
}

QString QKeySequenceConverter::xkbToQKeySequence(const QString &xkbString)
{
    if (xkbString.isEmpty()) return QString();

    // 这一步逻辑保持不变：解析 XKB 格式 -> 提取 Modifiers -> 转换 KeyName
    QStringList parts;
    QString remain = xkbString;
    
    // 1. 提取修饰键
    if (remain.contains("<Control>")) { parts << "Ctrl"; remain.replace("<Control>", ""); }
    if (remain.contains("<Shift>")) { parts << "Shift"; remain.replace("<Shift>", ""); }
    if (remain.contains("<Alt>")) { parts << "Alt"; remain.replace("<Alt>", ""); }
    if (remain.contains("<Super>") || remain.contains("<Meta>")) { 
        parts << "Meta"; 
        remain.replace("<Super>", ""); 
        remain.replace("<Meta>", ""); 
    }
    
    // 2. 转换主键
    QString keyName = remain;
    const auto &map = getXkbToQtMap();
    if (map.contains(keyName)) {
        keyName = map.value(keyName);
    } else {
        // Fallback: 如果不在我们的map中（例如普通字母 A, B, 1, 2），
        // XKB 通常是 "a", "b", "1" (或者 "A" if shifted? XKB symbols variate)
        // Qt 期望 "A", "B", "1"
        // 尝试首字母大写
         if (keyName.length() > 0 && keyName[0].isLower()) {
             keyName[0] = keyName[0].toUpper();
         }
    }
    
    if (!keyName.isEmpty()) parts << keyName;
    return parts.join("+");
}

QString QKeySequenceConverter::qKeySequenceToXkb(const QString &qksString)
{
    if (qksString.isEmpty()) return QString();
    
    // 解析 QKeySequence 字符串: "Ctrl+Alt+Volume Mute"
    // 注意: split("+") 可能切分 key name 中含有的 + 号 (虽然 Qt key names 极少包含 +)
    // 但 "Ctrl++" (Ctrl + Plus) 是可能的。
    // Qt PortableText ensures "Ctrl++" if key is Plus.
    
    QString result;
    // 使用 QKeySequence::fromString 解析更安全
    QKeySequence seq = QKeySequence::fromString(qksString, QKeySequence::PortableText);
    if (!seq.isEmpty()) {
        QKeyCombination combo = seq[0];
        Qt::KeyboardModifiers mods = combo.keyboardModifiers();
        Qt::Key key = combo.key();
        
        if (mods & Qt::ControlModifier) result += "<Control>";
        if (mods & Qt::ShiftModifier) result += "<Shift>";
        if (mods & Qt::AltModifier) result += "<Alt>";
        if (mods & Qt::MetaModifier) result += "<Super>";
        
        // 转换 Key
        // 先获取 Qt String Name
        QString qtKeyName = QKeySequence(key).toString(QKeySequence::PortableText);
        
        // 查找映射
        const auto &map = getQtToXkbMap();
        if (map.contains(qtKeyName)) {
            result += map.value(qtKeyName);
        } else {
            // 如果只有 1 个字符，保持原样 (A, B, 1) or convert to lower/symbol?
            // XKB keysym for 'A' is usually 'A' or 'a' depending on level. 
            // For shortcuts, usually implies standard keysym.
            result += qtKeyName;
        }
        return result;
    }
    
    return qksString; // Fallback
}

QKeySequence QKeySequenceConverter::toQKeySequence(const QString &standardName)
{
    // 强制使用 PortableText 格式，确保与我们的标准名称匹配
    return QKeySequence::fromString(standardName, QKeySequence::PortableText);
}

QString QKeySequenceConverter::toQKeySequenceString(const QKeyCombination &combination)
{
    // 直接使用 Qt API
    return QKeySequence(combination).toString(QKeySequence::PortableText);
}

QString QKeySequenceConverter::toQKeySequenceString(Qt::Key key, Qt::KeyboardModifiers modifiers)
{
    return toQKeySequenceString(QKeyCombination(modifiers, key));
}

bool QKeySequenceConverter::isMultimediaKey(Qt::Key key)
{
    return (key >= Qt::Key_Back && key <= Qt::Key_Calculator) ||
           (key >= Qt::Key_AudioRewind && key <= Qt::Key_MediaLast);
}

QString QKeySequenceConverter::multimediaKeyToQKeySequenceName(Qt::Key key)
{
    // 直接使用 Qt API
    return QKeySequence(key).toString(QKeySequence::PortableText);
}

QString QKeySequenceConverter::xkbMultimediaToQKeySequence(const QString &xkbName)
{
    const auto &map = getXkbToQtMap();
    return map.value(xkbName, xkbName);
}
