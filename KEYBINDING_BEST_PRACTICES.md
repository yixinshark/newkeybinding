# 最佳实践：Wayland 快捷键名称配置指南

根据你的 Wayland 协议定义以及 Qt6 源码分析，我们建议如下配置方案。

## 🎯 核心结论

**请使用 Qt 标准名称 ("Meta+Volume Mute") 作为配置和协议的标准格式。**

不要在配置文件或协议中使用 XKB 格式 (如 `<Super>XF86AudioMute`)。

### 为什么？
1.  **协议合规**：`bind_key` 协议明确要求使用 *"string format used by QKeySequence"*。
2.  **Qt 标准**：Qt 源码表定义的标准名称是带空格的可读名称 (如 `"Volume Mute"`)。
3.  **抽象层**：使用 Qt 名称可以屏蔽底层平台差异 (X11 vs Wayland vs Windows)。

## 📝 推荐配置写法

| 功能 | ❌ 不推荐 (XKB) | ✅ 推荐配置 (Qt Standard) |
| :--- | :--- | :--- |
| **静音** | `XF86AudioMute` | `Volume Mute` |
| **音量+** | `XF86AudioRaiseVolume` | `Volume Up` |
| **音量-** | `XF86AudioLowerVolume` | `Volume Down` |
| **播放/暂停** | `XF86AudioPlay` | `Media Play` |
| **亮度+** | `XF86MonBrightnessUp` | `Monitor Brightness Up` |
| **显示桌面** | `Super_R` / `<Super>D` | `Meta+D` |
| **打开终端** | `<Control><Alt>T` | `Ctrl+Alt+T` |

*注意：Qt 格式中使用 `Meta` 代表 Super 键，且多媒体键名称通常包含空格。*

## 🔄 架构设计

建议在应用的边界处进行格式转换，保持核心逻辑纯净。

```mermaid
graph TD
    A[配置文件 config.ini] -->|读取: "Meta+Volume Mute"| B(应用程序)
    B -->|发送: "Meta+Volume Mute"| C[Wayland Compositor]
    
    B --X11环境下--> D[转换器]
    D -->|转换: "Volume Mute" -> "XF86AudioMute"| E[X11 GrabKey]
```

## 🛠️ 代码适配

我们已经更新了 `QKeySequenceConverter` 工具类，它现在完全支持这些带空格的 Qt 标准名称，并能正确地将它们转换为 XKB 格式以适配 X11。

### 示例代码

```cpp
// 1. 生成符合协议的标准名称
QString keyName = QKeySequenceConverter::toQKeySequenceString(Qt::Key_VolumeMute, Qt::NoModifier);
// 结果: "Volume Mute"

// 2. 发送给 Wayland
wayland->bind_key("mute", keyName, ACTION_MUTE);

// 3. (仅在X11下) 转换为XKB格式
if (isX11) {
    QString xkbName = QKeySequenceConverter::qKeySequenceToXkb(keyName);
    // 结果: "XF86AudioMute"
    x11_grab_key(xkbName);
}
```
