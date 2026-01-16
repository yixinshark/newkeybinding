# Deepin 快捷键服务架构设计详细文档

## 1. 简介

本文档提供了新版 Deepin 快捷键服务的全面技术设计。它是实施的蓝图，详细说明了类结构、数据流和具体的技术决策。该服务旨在成为一个强大的、跨平台（X11 和 Wayland）的守护进程，使用基于 DConfig 的动态、应用程序驱动的配置模型来管理全局快捷键。

## 2. 系统架构

该系统建立在模块化架构之上，将配置、核心逻辑、后端抽象和动作执行分离开来。

### 2.1 高级模块

1.  **ShortcutManager（快捷键服务协调器）**: 顶层协调器，负责创建和管理所有子组件、处理平台差异、协调协议生命周期和统一提交、注册 DBus 服务。
2.  **ConfigLoader（配置加载器）**: 处理 DConfig 交互、解析和更新。
3.  **KeybindingManager（快捷键管理器）**: 管理键盘快捷键的注册、查询、修改，提供 `org.deepin.dde.Keybinding1` DBus 接口。
4.  **GestureManager（手势管理器）**: 管理手势快捷键的注册、查询、修改，提供 `org.deepin.dde.Gesture1` DBus 接口（仅 Wayland）。
5.  **BackendAbstraction（后端抽象）**: X11 和 Wayland 的接口，包括 `AbstractKeyHandler` 和 `AbstractGestureHandler`。
6.  **TreelandShortcutWrapper（Treeland 协议封装）**: 封装 Wayland 协议交互，提供统一的 commit 机制。
7.  **ActionExecutor（动作执行器）**: 通过 `QProcess` 处理命令执行（dde-am 执行）。
8.  **TranslationManager（翻译管理器）**: 处理快捷键名称的国际化加载与翻译。

### 2.1.1 跨平台按键名称处理

为了屏蔽 X11 和 Wayland 的差异，系统内部统一使用 **Qt 标准按键名称**（QKeySequence PortableText 格式）。

*   **Wayland**: 直接使用 Qt 标准名称与 Compositor 交互（协议要求）。
*   **X11**: 在 `X11KeyHandler` 中使用 `QKeySequenceConverter` 将 Qt 标准名称转换为 XKB 格式（如 `Meta+D` -> `<Super>d`），然后再调用 XCB 接口进行抓取。

#### 模块图

```mermaid
graph TB
    subgraph Entry["入口层"]
        Main["main.cpp"]
    end

    subgraph Coordinator["协调层"]
        SM["ShortcutManager 服务协调器"]
    end

    subgraph Business["业务层"]
        KM["KeybindingManager 快捷键管理"]
        GM["GestureManager 手势管理"]
    end

    subgraph Support["支撑层"]
        CL["ConfigLoader 配置加载"]
        TM["TranslationManager 翻译管理"]
        AE["ActionExecutor 动作执行"]
    end

    subgraph Abstract["抽象层"]
        AKH["AbstractKeyHandler"]
        AGH["AbstractGestureHandler"]
    end

    subgraph BackendX11["后端层 - X11"]
        X11H["X11KeyHandler"]
    end

    subgraph BackendWayland["后端层 - Wayland"]
        WKH["WaylandKeyHandler"]
        WGH["WaylandGestureHandler"]
        TW["TreelandShortcutWrapper"]
    end

    subgraph Storage["存储层"]
        DC[("DConfig")]
    end

    Main --> SM
    SM --> KM
    SM --> GM
    
    KM --> CL
    KM --> TM
    KM --> AE
    KM --> AKH
    GM --> CL
    GM --> TM
    GM --> AE
    GM --> AGH

    X11H -.->|实现| AKH
    WKH -.->|实现| AKH
    WGH -.->|实现| AGH
    
    WKH --> TW
    WGH --> TW

    CL --> DC
```

#### 数据流图

```mermaid
graph LR
    subgraph Input["输入"]
        KEY["按键事件"]
        GESTURE["手势事件"]
        DBUS["DBus调用"]
    end

    subgraph Process["处理"]
        HANDLER["Handler 事件捕获"]
        MANAGER["Manager 业务处理"]
        EXECUTOR["Executor 动作执行"]
    end

    subgraph Output["输出"]
        CMD["执行命令"]
        APP["启动应用"]
        SIGNAL["DBus信号"]
    end

    KEY --> HANDLER
    GESTURE --> HANDLER
    HANDLER --> MANAGER
    DBUS --> MANAGER
    MANAGER --> EXECUTOR
    EXECUTOR --> CMD
    EXECUTOR --> APP
    MANAGER --> SIGNAL
```

#### 组件关系表

| 层级 | 组件 | 职责 | DBus 接口 |
|-----|------|-----|----------|
| 协调层 | ShortcutManager | 服务协调、平台判断、生命周期管理 | - |
| 业务层 | KeybindingManager | 键盘快捷键注册、查询、修改 | org.deepin.dde.Keybinding1 |
| 业务层 | GestureManager | 手势快捷键注册、查询、修改 | org.deepin.dde.Gesture1 |
| 支撑层 | ConfigLoader | DConfig 配置读取与监听 | - |
| 支撑层 | TranslationManager | 国际化翻译 | - |
| 支撑层 | ActionExecutor | 命令/应用执行 | - |
| 抽象层 | AbstractKeyHandler | 按键处理抽象接口 | - |
| 抽象层 | AbstractGestureHandler | 手势处理抽象接口 | - |
| 后端层 | X11KeyHandler | X11 按键抓取（实现 AbstractKeyHandler） | - |
| 后端层 | WaylandKeyHandler | Wayland 按键绑定（实现 AbstractKeyHandler） | - |
| 后端层 | WaylandGestureHandler | Wayland 手势绑定（实现 AbstractGestureHandler） | - |
| 后端层 | TreelandShortcutWrapper | Treeland 协议封装 | - |

### 2.2 类结构

```mermaid
classDiagram
    class ShortcutManager {
        -bool m_isWayland
        -TreelandShortcutWrapper* m_treelandShortcutWrapper
        -ConfigLoader* m_loader
        -ActionExecutor* m_executor
        -TranslationManager* m_translationManager
        -AbstractKeyHandler* m_keyHandler
        -AbstractGestureHandler* m_gestureHandler
        -KeybindingManager* m_keybindingManager
        -GestureManager* m_gestureManager
        +init() bool
        -registerDBusService() bool
        -registerAll()
        -onProtocolInactive()
    }

    class KeybindingManager {
        -ConfigLoader* m_loader
        -AbstractKeyHandler* m_keyHandler
        -ActionExecutor* m_executor
        -TranslationManager* m_translationManager
        -QMap~QString,KeyConfig~ m_keyConfigsMap
        +registerAllShortcuts()
        +clearState()
        +ListAllShortcuts() QList~ShortcutInfo~
        +ModifyHotkeys(id, newHotkeys) bool
        +GetNumLockState() uint
        +GetCapsLockState() uint
        -onKeyActivated(shortcutId)
    }

    class GestureManager {
        -ConfigLoader* m_loader
        -AbstractGestureHandler* m_gestureHandler
        -ActionExecutor* m_executor
        -TranslationManager* m_translationManager
        -QMap~QString,GestureConfig~ m_gestureConfigsMap
        +registerAllGestures()
        +clearState()
        +ListAllGestures() QList~GestureInfo~
        +ModifyGesture(id, action) bool
        -onGestureActivated(gestureId)
    }

    class ConfigLoader {
        -QList~KeyConfig~ m_keys
        -QList~GestureConfig~ m_gestures
        -QMap~QString,DConfig*~ m_configs
        +scanForConfigs()
        +reload()
        +resetConfig()
        +updateValue(id, key, value)
        +keys() QList~KeyConfig~
        +gestures() QList~GestureConfig~
    }

    class AbstractKeyHandler {
        <<interface>>
        +registerKey(KeyConfig config) bool
        +unregisterKey(QString shortcutId) bool
        +commit() bool
        +getCapsLockState() bool
        +getNumLockState() bool
        +setCapsLockState(bool on)
        +setNumLockState(bool on)
        signal keyActivated(QString shortcutId)
    }

    class AbstractGestureHandler {
        <<interface>>
        +registerGesture(GestureConfig config) bool
        +unregisterGesture(QString appId) bool
        +commit() bool
        signal activated(QString name)
    }

    class TreelandShortcutWrapper {
        -struct::treeland_shortcut_manager_v2* m_boundObject
        +bindKey(name, key, mode, action) bool
        +bindSwipeGesture(name, finger, direction, action) bool
        +bindHoldGesture(name, finger, action) bool
        +unbind(name) bool
        +commit()
        +commitAndWait(timeoutMs) bool
        +initProtocol()
        signal ready()
        signal protocolInactive()
        signal activated(QString name)
        signal commitStatus(bool success)
    }

    class X11KeyHandler {
        +registerKey(KeyConfig config) bool
        +unregisterKey(QString shortcutId) bool
        +getCapsLockState() bool
        +getNumLockState() bool
        +setCapsLockState(bool on)
        +setNumLockState(bool on)
    }

    class WaylandKeyHandler {
        -TreelandShortcutWrapper* m_wrapper
        +registerKey(KeyConfig config) bool
        +unregisterKey(QString shortcutId) bool
        +commit() bool
    }

    class WaylandGestureHandler {
        -TreelandShortcutWrapper* m_wrapper
        +registerGesture(GestureConfig config) bool
        +unregisterGesture(QString appId) bool
        +commit() bool
    }

    class ActionExecutor {
        +execute(BaseConfig config)
        -runCommand(QStringList cmd)
        -runApp(QString appId)
    }

    class TranslationManager {
        -QMap~QString,QTranslator*~ m_translators
        -QString m_currentLanguage
        +init()
        +reload()
        +translate(appId, key) QString
    }

    ShortcutManager --> ConfigLoader
    ShortcutManager --> KeybindingManager
    ShortcutManager --> GestureManager
    ShortcutManager --> TreelandShortcutWrapper
    ShortcutManager --> AbstractKeyHandler
    ShortcutManager --> AbstractGestureHandler
    ShortcutManager --> ActionExecutor
    ShortcutManager --> TranslationManager

    KeybindingManager --> ConfigLoader
    KeybindingManager --> AbstractKeyHandler
    KeybindingManager --> ActionExecutor
    KeybindingManager --> TranslationManager

    GestureManager --> ConfigLoader
    GestureManager --> AbstractGestureHandler
    GestureManager --> ActionExecutor
    GestureManager --> TranslationManager

    AbstractKeyHandler <|-- X11KeyHandler
    AbstractKeyHandler <|-- WaylandKeyHandler
    AbstractGestureHandler <|-- WaylandGestureHandler
    
    WaylandKeyHandler --> TreelandShortcutWrapper
    WaylandGestureHandler --> TreelandShortcutWrapper
```

## 3. 配置格式规范

### 3.1 应用/系统提供快捷键配置dconfig文件

应用提供快捷键配置，每个快捷键提供一个dconfig配置，要求如下：

**配置文件字段说明：**

- `appId`: 应用程序Id

- `displayName`: 快捷键显示名称字段。
  
- `hotkeys`: 按键组合列表，支持配置多个，如 `["Meta+L", "Meta+R"]`。支持两种格式：
  
  1. **Qt 标准按键名称**（推荐）：如 `Meta+D`, `Volume Mute`，避免使用 XKB 格式（如 `<Super>D`, `XF86AudioMute`）。参看Qt标准按键名称：https://codebrowser.dev/qt6/qtbase/src/gui/kernel/qkeysequence.cpp.html#keyname
  
  2. **Linux 按键码**（用于特殊按键）：对于 Qt 未定义的特殊按键（如厂商自定义按键），可以直接使用 Linux 内核按键码。支持10进制和16进制格式：
     - 10进制：`"530"` （从 evtest 工具获取）
     - 16进制：`"0x212"` （从 input-event-codes.h 获取）
     
     常见特殊按键码（参考 linux/input-event-codes.h）：
     - `530` (0x212): KEY_TOUCHPAD_TOGGLE - 触摸板开关
     - `531` (0x213): KEY_TOUCHPAD_ON - 触摸板开
     - `532` (0x214): KEY_TOUCHPAD_OFF - 触摸板关
     - `116` (0x74): KEY_POWER - 电源键
     - `248` (0xf8): KEY_MICMUTE - 麦克风静音
     - `247` (0xf7): KEY_RFKILL - 飞行模式
     - `228` (0xe4): KEY_KBDILLUMTOGGLE - 键盘背光切换
     
     按键码通过 `org.deepin.dde.KeyEvent1` 系统服务（libinput）监听，X11 和 Wayland 下均可工作。

- `triggerType`: 行为触发类型，枚举：command：1，app：2，action：3（ treeland协议中定义）

- `triggerValue`: 快捷键触发行为值，command：/path/to/exe --args，/path/to/sh --args，app：deepin-editor

  如果是command的话，**二进制和参数分开写**，如：["/path/to/exe","arg1","arg2","arg..."]

- `category`: 快捷键分类（system/app/custom，对应1,2,3）

- `enabled`: 是否启用（默认true，可供overrided）

- `modifiable`: 用户是否可以修改（应用提供配置默认true，系统快捷键不可修改的为false，如果不可修改，则不需要监听配置文件的变化）

- `keyEventFlags`: （可选）按键事件触发方式标志位，用于指定快捷键在何种按键事件时触发。这是一个位域值，可以组合使用：
  - `1` (0x1): 按下时触发 (Press)
  - `2` (0x2): 释放时触发 (Release) - **默认值**
  - `4` (0x4): 重复时触发 (Repeat，即长按自动重复)
  - 组合示例：`5` = Press + Repeat (1 + 4)，适用于音量调节、亮度调节等需要长按连续触发的快捷键
  
  如果配置文件中未指定此字段，默认为 `2` (Release)，即按键释放时触发，这与传统快捷键行为一致。

**注意：**

triggerType:

1. command的时候，triggerValue支持可执行二进制，可执行脚本，并且支持带参数，暂时不支持非安装的desktop路径。如：["dbus-send", "--print-reply"," --dest=com.deepin.Screenshot"," /com/deepin/Screenshot"," com.deepin.Screenshot.StartScreenshot"]，如：["/usr/lib/deepin-daemon/default-terminal"]
2. app类型，可以使用dde-am --list来查找appId, 如："deepin-editor"
3. action类型，为treeland协议 中定义的action类型

**配置例子：**

```json
{
  "magic": "dsg.config.meta",
  "version": "1.0",
  "contents": {
    "appId": {
      "value": "deepin-terminal",
      "serial": 0,
      "flags": [],
      "name": "appId",
      "name[zh_CN]": "提供快捷键应用Id",
      "description": "provide shortcut app id",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "displayName": {
      "value": "terminal",
      "serial": 0,
      "flags": [],
      "name": "displayName",
      "name[zh_CN]": "快捷键名称",
      "description": "shortcut name",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "hotkeys": {
      "value": ["Ctrl+Alt+T"],
      "serial": 0,
      "flags": [],
      "name": "hotkeys",
      "name[zh_CN]": "快捷键组合",
      "description": "hotkeys，按键组合列表，支持配置多个，如 `['Meta+L', 'Meta+R']`。请使用 Qt 标准名称。",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "triggerType": {
      "value": 1,
      "serial": 0,
      "flags": [],
      "name": "triggerType",
      "name[zh_CN]": "快捷键触发动作类型",
      "description": "枚举：command：1，app：2，action：3",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "triggerValue": {
      "value": ["/path/to/exe","arg1","arg2","arg..."],
      "serial": 0,
      "flags": [],
      "name": "triggerValue",
      "name[zh_CN]": "快捷键触发动作",
      "description": "根据triggerType类型，来决定这里填充",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "category": {
      "value": 2,
      "serial": 0,
      "flags": [],
      "name": "category",
      "name[zh_CN]": "快捷键类别，枚举：system/app/custom，对应1,2,3",
      "description": "category",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "enabled": {
      "value": true,
      "serial": 0,
      "flags": [],
      "name": "enabled",
      "name[zh_CN]": "使能",
      "description": "是否启用快捷键",
      "permissions": "readonly",
      "visibility": "private"
    },
    "modifiable": {
      "value": true,
      "serial": 0,
      "flags": [],
      "name": "modifiable",
      "name[zh_CN]": "能否修改快捷键",
      "description": "能否修改快捷键",
      "permissions": "readonly",
      "visibility": "private"
    },
    "keyEventFlags": {
      "value": 2,
      "serial": 0,
      "flags": [],
      "name": "keyEventFlags",
      "name[zh_CN]": "按键事件标志",
      "description": "按键事件触发方式: 1=按下, 2=释放(默认), 4=重复, 可组合(如5=按下+重复)",
      "permissions": "readonly",
      "visibility": "private"
    }
  }
}
```

### 3.2 用户自定义快捷键

1. 用户需要配置“名称”，“命令”（包括全路径二进制/dbus调用/desktop全路径），快捷键按键组合
2. 配置文件格式如上，类别为custom。有dconfig生成，不用处理翻译问题，displayName 显示用户输入的名称

### 3.3 系统快捷键，仅提示性快捷键

如执行了音量减小/增大等，不需要快捷键服务执行具体功能操作的快捷键，只需要给出提示如OSD显示的快捷键，现有快捷键服务是通过按键判断，然后调用OSD dbus，新版改用如上配置文件，提前配置好对应按键需要显示的DBus调用。

### 3.4 手势快捷键配置dconfig文件

- `appId`: 应用程序Id

- `displayName`: 手势快捷键显示名称（**此处需要提供翻译 **）

- `gestureType`: 手势类型，如 `1-swipe，2-hold`

- `fingerCount`: 手指个数，如3指向上

- `direction`: 手指滑动的方向，0-none，1-down，2-left，3-up，4-right，treelande协议中定义

- `triggerType`: 行为触发类型，枚举：command：1，app：2，action：3（ treeland协议中定义）

- `triggerValue`: 快捷键触发行为值，command：/path/to/exe --args，/path/to/sh --args，app：deepin-editor

  如果是command的话，**二进制和参数分开写**，如：["/path/to/exe","arg1","arg2","arg..."]

- `enabled`: 是否启用（默认true，可供overrided）

- `modifiable`: 用户是否可以修改（应用提供配置默认true，系统快捷键不可修改的为false，如果不可修改，则不需要监听配置文件的变化）

````json
{
  "magic": "dsg.config.meta",
  "version": "1.0",
  "contents": {
    "appId": {
      "value": "treeland",
      "serial": 0,
      "flags": [],
      "name": "appId",
      "name[zh_CN]": "提供手势快捷键应用Id",
      "description": "provide shortcut app id",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "displayName": {
      "value": "terminal",
      "serial": 0,
      "flags": [],
      "name": "displayName",
      "name[zh_CN]": "快捷键名称",
      "description": "shortcut name",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "gestureType": {
      "value": 1,
      "serial": 0,
      "flags": [],
      "name": "gestureType",
      "name[zh_CN]": "手势类型",
      "description": "枚举：1-swipe，2-hold",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "fingerCount": {
      "value": 3,
      "serial": 0,
      "flags": [],
      "name": "fingerCount",
      "name[zh_CN]": "手指个数",
      "description": "手指个数，如三指",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "direction": {
      "value": 2,
      "serial": 0,
      "flags": [],
      "name": "方向",
      "name[zh_CN]": "手指滑动方向",
      "description": "手指滑动方向，枚举：0-none，1-down，2-left，3-up，4-right",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "triggerType": {
      "value": 3,
      "serial": 0,
      "flags": [],
      "name": "triggerType",
      "name[zh_CN]": "快捷键触发动作类型",
      "description": "枚举：command：1，app：2，action：3",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "triggerValue": {
      "value": [3],
      "serial": 0,
      "flags": [],
      "name": "triggerValue",
      "name[zh_CN]": "快捷键触发动作",
      "description": "根据triggerType类型，来决定这里填充",
      "permissions": "readwrite",
      "visibility": "private"
    },
    "enabled": {
      "value": true,
      "serial": 0,
      "flags": [],
      "name": "enabled",
      "name[zh_CN]": "使能",
      "description": "是否启用快捷键",
      "permissions": "readonly",
      "visibility": "private"
    },
    "modifiable": {
      "value": false,
      "serial": 0,
      "flags": [],
      "name": "modifiable",
      "name[zh_CN]": "能否修改快捷键",
      "description": "能否修改快捷键",
      "permissions": "readonly",
      "visibility": "private"
    }
  }
}
````
手势快捷键只需要在wayland下实现。

### 3.5 快捷键配置文件安装要求

1. 安装在/usr/share/dsg/configs/org.deepin.dde.keybinding/，org.deepin.dde.keybinding这个appId下
2. subpath格式要求为，快捷键：**appId.shortcut.xxx**，**appId.gesture.xxx**，其中“xxx”可以使用配置文件中的displayName字段值
3. 文件名统一为org.deepin.shortcut.json

**如**：/usr/share/dsg/configs/org.deepin.dde.keybinding/deepin-mail.shortcut.aaa/org.deepin.shortcut.json

/usr/share/dsg/configs/org.deepin.dde.keybinding/deepin-mail.gesture.xxx/org.deepin.shortcut.json

### 3.6 快捷键displayName翻译文件

提供快捷键配置文件的应用，需要处理配置文件中displayName 字段的翻译qm文件，以便快捷键服务在 `localLanguageName` 字段中返回本地化名称。

1.  **QM 文件部署**: 应用应当将生成的 `.qm` 文件安装至 `/usr/share/org.deepin.dde.keybinding/translations/<appId>/`。
    - 示例：`/usr/share/org.deepin.dde.keybinding/translations/deepin-editor/deepin-editor_zh_CN.qm`
    - **规范**: 采用子目录归档，文件名强制要求为 `{appId}_{lang}.qm`。
2.  **命名规范**: 目录名必须为 `appId`，文件名必须遵循 `{appId}_{lang}.qm` 格式。
3.  **工具支持**: 快捷键服务提供了一个 CMake 扩展模块 `DdeShortcutI18n`，开发者可以通过调用 `dde_shortcut_add_translations` 函数来全自动完成从 JSON 提取逻辑键并集成到 Qt 翻译流的工作。
4.  **翻译上下文**: 使用 `appId` 作为翻译上下文 (Context)，`displayName` 的 `value` 字段作为源文本 (Source Text)。

### 3.7 应用注册机制

为了方便 `dde-shortcut-manager` 发现并加载各应用的 DConfig 配置，应用在安装时需要注册自己的配置路径。

1.  **注册目录**: `/usr/share/deepin/org.deepin.dde.keybinding/`
2.  **文件格式**: INI 格式文件，文件名建议为 `appId.ini`（如 `deepin-terminal.ini`）。
3.  **文件内容**:
    由于一个应用可能包含多个快捷键配置（对应多个 DConfig subPath），支持配置多个路径，使用分号分隔。
    ```ini
    [Config]
    SubPaths=appId.shortcut.newwindow;appId.shortcut.settings ; DConfig subPaths 列表，分号分隔
    ```

### 3.8 部署与热加载 (Debian Triggers)

为了确保应用安装后快捷键服务能立即感知并加载新配置，采用以下机制：

1.  **DBus 接口**: 在 `org.deepin.dde.Keybinding1` 接口中新增 `ReloadConfigs()` 方法，用于触发重新扫描和加载配置。
2.  **Debian Triggers**: 项目将包含 `debian/triggers` 文件，监听 `/usr/share/deepin/org.deepin.dde.keybinding` 目录。
    ```text
    # debian/triggers
    interest /usr/share/deepin/org.deepin.dde.keybinding
    ```
3.  **触发动作**: 当有应用在该目录下安装或删除文件时，`activates-noawait` 触发器会运行 `postinst` 脚本（或专门的 trigger 脚本），该脚本执行以下命令通知服务重载：
    ```bash
    dbus-send --session --type=method_call --dest=org.deepin.dde.Keybinding1 /org/deepin/dde/Keybinding1 org.deepin.dde.Keybinding1.ReloadConfigs
    ```
    *注意*：不再使用运行时文件监听器 (`QFileSystemWatcher`)，以减少资源消耗并保持机制简单可靠。

## 4. wayland下协议

### 4.1 treeland_shortcut_manager_v2

````xml
<?xml version="1.0" encoding="UTF-8"?>
<protocol name="treeland_shortcut_manager_v2">
    <copyright><![CDATA[
    SPDX-FileCopyrightText: 2024-2025 UnionTech Software Technology Co., Ltd.
    SPDX-License-Identifier: MIT
    ]]></copyright>
    <interface name="treeland_shortcut_manager_v2" version="1">
        <description summary="global shortcuts manager for treeland">
            This interface allows privileged clients to register global shortcuts.

            In treeland, global shortcuts are managed in a per-user context.
            Shortcuts for different users are isolated, and will not interfere with each other.
            This allows multiple users to use their own set of global Shortcuts
            on the same system without conflicts.
            This behavior is transparent to the clients of this interface (i.e 
            the user context used by this protocol is the same as that of the client.)

            Warning! The protocol described in this file is currently in the testing
            phase. Backward compatible changes may be added together with the
            corresponding interface version bump. Backward incompatible changes can
            only be done by creating a new major version of the extension.
        </description>

        <request name="destroy" type="destructor" since="1">
            <description summary="destroy the shortcut manager">
                Destroy the shortcut manager.
                Existing shortcuts created through this interface remain valid.
            </description>
        </request>

        <request name="acquire" since="1">
            <description summary="acquire the shortcut manager">
                Acquire the shortcut manager for the current client.

                This request must be sent before any bind/unbind request can be performed.
                
                Only one client hold exclusive control of the shortcut manager at a time,
                for a given session.
                If the shortcut manager is already acquired by another client, an protocol error
            </description>
        </request>
        
        <request name="bind_key" since="1">
            <description summary="bind a key sequence to a compositor action">
                Bind a key sequence to a compositor action.

                The key sequence is specified in the string format used by QKeySequence,
                see https://doc.qt.io/qt-6/qkeysequence.html#toString for details.

                Sending this request without first acquiring the shortcut manager
                will result in a `not_acquired` protocol error.

                The name argument must be unique among all existing bindings.
                If a binding with the same name already exists, the bind_key request will fail.

                The action argument specifies the compositor action to be executed
                when the key sequence is activated.
                If a binding with the same key sequence and action already exists,
                the bind_key request will fail.

                Note that the binding will not take effect until a commit request is sent.
            </description>
            <arg name="name" type="string" summary="unique name for the keybinding"/>
            <arg name="key" type="string" summary="key sequence for the keybinding"/>
            <arg name="action" type="uint" enum="action" summary="compositor action to be executed"/>
        </request>

        <request name="bind_swipe_gesture" since="1">
            <description summary="bind a swipe gesture to a compositor action">
                Bind a swipe gesture to a compositor action.

                Sending this request without first acquiring the shortcut manager
                will result in a `not_acquired` protocol error.

                The name argument must be unique among all existing bindings.
                If a binding with the same name already exists, the bind_swipe_gesture request will fail.

                The direction argument specifies the direction towards which the swipe gesture must be performed.
                If this argument is not one of the defined enum values, the bind_swipe_gesture request will fail.

                The action argument specifies the compositor action to be executed
                when the swipe gesture is activated.
                If a binding with the same gesture and action already exists,
                the bind_swipe_gesture request will fail.

                Note that the binding will not take effect until a commit request is sent.
            </description>
            <arg name="name" type="string" summary="unique name for the swipe gesture"/>
            <arg name="finger" type="uint" summary="number of fingers required for the swipe gesture"/>
            <arg name="direction" type="uint" enum="direction" summary="direction of the swipe gesture"/>
            <arg name="action" type="uint" enum="action" summary="compositor action to be executed"/>
        </request>

        <request name="bind_hold_gesture" since="1">
            <description summary="bind a hold gesture to a compositor action">
                Bind a hold gesture to a compositor action.

                Sending this request without first acquiring the shortcut manager
                will result in a `not_acquired` protocol error.

                The name argument must be unique among all existing bindings.
                If a binding with the same name already exists, the bind_hold_gesture request will fail.

                The action argument specifies the compositor action to be executed
                when the hold gesture is activated.
                If a binding with the same gesture and action already exists,
                the bind_hold_gesture request will fail.

                Note that the binding will not take effect until a commit request is sent.
            </description>
            <arg name="name" type="string" summary="unique name for the hold gesture"/>
            <arg name="finger" type="uint" summary="number of fingers required for the hold gesture"/>
            <arg name="action" type="uint" enum="action" summary="compositor action to be executed"/>
        </request>

        <request name="commit" since="1">
            <description summary="commit the pending bindings">
                Commit the pending bindings.

                This request applies all the bind_key, bind_swipe_gesture and bind_hold_gesture
                requests sent since the last commit.

                After processing this request, the compositor will emit a commit_status event
                indicating whether the commit was successful or not.

                On a successful commit, all the pending bindings will take effect.
                On a failed commit, none of the pending bindings will take effect.

                Sending this request without first acquiring the shortcut manager
                will result in a `not_acquired` protocol error.

                Sending a further commit request without waiting for the `commit_status` event
                will result in a `invalid_commit` protocol error.
            </description>
        </request>

        <request name="unbind" since="1">
            <description summary="remove an existing binding">
                Remove an existing binding.

                The binding to be removed is identified by its unique name.
                If no binding with the specified name exists, the unbind request has no effect.
            </description>
            <arg name="name" type="string" summary="unique name of the binding to be removed"/>
        </request>

        <event name="activated" since="1">
            <description summary="a shortcut has been activated">
                This event is emitted when a binding registered with action `notify` is activated.
            </description>
            <arg name="name" type="string" summary="binding id of the activated shortcut"/>
        </event>

        <event name="commit_status" since="1">
            <description summary="the status of the last commit">
                This event is emitted in response to a commit request,
                indicating whether the commit was successful or not.

                Sending a further commit request without waiting for this event
                to be sent will result in a `invalid_commit` protocol error.
            </description>
            <arg name="success" type="uint" summary="indicates whether the last commit was successful"/>
        </event>

        
        <enum name="direction" since="1">
            <entry name="down" value="1"/>
            <entry name="left" value="2"/>
            <entry name="up" value="3"/>
            <entry name="right" value="4"/>
        </enum>
        
        <enum name="action" since="1">
            <description summary="compositor actions">
                Compositor actions that can be assigned to a shortcut.
            </description>
            <entry name="notify" value="1"/>
            <entry name="workspace_1" value="2"/>
            <entry name="workspace_2" value="3"/>
            <entry name="workspace_3" value="4"/>
            <entry name="workspace_4" value="5"/>
            <entry name="workspace_5" value="6"/>
            <entry name="workspace_6" value="7"/>
            <entry name="prev_workspace" value="8"/>
            <entry name="next_workspace" value="9"/>
            <entry name="show_desktop" value="10"/>
            <entry name="maximize" value="11"/>
            <entry name="cancel_maximize" value="12"/>
            <entry name="move_window" value="13"/>
            <entry name="close_window" value="14"/>
            <entry name="show_window_menu" value="15"/>
            <entry name="toggle_multitask_view" value="16"/>
            <entry name="toggle_fps_display" value="17"/>
            <entry name="lockscreen" value="18"/>
            <entry name="shutdown_menu" value="19"/>
            <entry name="quit" value="20"/>
            <entry name="taskswitch_next" value="21"/>
            <entry name="taskswitch_prev" value="22"/>
            <entry name="taskswitch_quick_advance" value="23"/>
        </enum>

        <enum name="error" since="1">
            <entry name="occupied" value="1"/>
            <entry name="not_acquired" value="2"/>
            <entry name="invalid_commit" value="3"/>
        </enum>
    </interface>
</protocol>

````

### 4.2 kde-keystate

获取特殊按键（Caps Lock，Num）状态协议：https://wayland.app/protocols/kde-keystate

## 5. 详细组件设计与实现参考

### 5.1 核心数据结构

```cpp
// shortcutconfig.h
#pragma once
#include <QString>
#include <QStringList>

enum class TriggerType {
    Command = 1,
    App,
    Action
};

// Key event flags (bitfield, matches Wayland protocol keybind_flag)
namespace KeyEventFlag {
    constexpr int Press = 0x1;    // Trigger on key press
    constexpr int Release = 0x2;  // Trigger on key release (default)
    constexpr int Repeat = 0x4;   // Trigger on key repeat (auto-repeat)
}

enum Category {
    System = 1,
    App,
    Custom
};

// 基础配置信息
struct BaseConfig {
    QString appId;              // 应用程序 ID
    QString subPath;            // DConfig subPath (e.g. [appId].shortcut.xxx)
    QString displayName;        // 本地化名称
    int category;               // 1: System, 2: App, 3: Custom
    bool enabled;
    bool modifiable;
    int triggerType;            // 1: Command, 2: App, 3: Action
    QStringList triggerValue;   // Command args, AppID, or Action Enum Value (as string list)

    QString getId() const { return subPath; }  // 使用 subPath 作为唯一标识
};

// 键盘快捷键配置
struct KeyConfig : public BaseConfig {
    QStringList hotkeys;    // 按键组合列表
    int keyEventFlags;      // KeyEventFlag 位域: Press=0x1, Release=0x2, Repeat=0x4

    KeyConfig() : keyEventFlags(KeyEventFlag::Release) {} // 默认为释放时触发

    bool isValid() const { return enabled && !appId.isEmpty() && !displayName.isEmpty() && !hotkeys.isEmpty(); }
};

enum class GestureType {
    Swipe = 1,
    Hold
};

// 手势快捷键配置
struct GestureConfig : public BaseConfig {
    int gestureType;        // 1: Swipe, 2: Hold
    int fingerCount;
    int direction;          // 0: None, 1: Down, 2: Left, 3: Up, 4: Right

    bool isValid() const { return enabled && !appId.isEmpty() && !displayName.isEmpty() && gestureType > 0 && fingerCount > 0; }
};
```

**注意**: 
- 配置的唯一标识使用 `subPath`（通过 `getId()` 方法获取），而非 `appId`
- `isValid()` 方法增加了 `enabled` 和 `displayName` 的检查

### 5.2 配置系统 (`ConfigLoader`)

**职责**: 负责从 DConfig 读取配置，并将其转换为 `KeyConfig` 或 `GestureConfig` 结构体。

**扫描路径**:
*   `/usr/share/dsg/configs/org.deepin.dde.keybinding/`
*   子目录格式: `appId.shortcut.xxx` 或 `appId.gesture.xxx`
*   文件名: `org.deepin.shortcut.json`

```cpp
// configloader.h
#pragma once
#include "core/shortcutconfig.h"

#include <QObject>
#include <QMap>
#include <QList>

#include <DConfig>

DCORE_USE_NAMESPACE

struct LoadedConfigs {
    QList<KeyConfig> keys;
    QList<GestureConfig> gestures;
};

class ConfigLoader : public QObject
{
    Q_OBJECT
public:
    explicit ConfigLoader(QObject *parent = nullptr);
    
    void scanForConfigs();
    void reload();
    void resetConfig();
    void updateValue(const QString &id, const QString &key, const QVariant &value);
    void dumpConfigs();
    
    QList<KeyConfig> keys() const { return m_keys; }
    QList<GestureConfig> gestures() const { return m_gestures; }

signals:
    void keyConfigChanged(const KeyConfig &config);
    void gestureConfigChanged(const GestureConfig &config);
    void configRemoved(const QString &id);

    void keyConfigAdded(const KeyConfig &config);
    void gestureConfigAdded(const GestureConfig &config);

private:
    QSet<QString> discoverSubPaths();
    bool needLoad(const QString &subPath);
    void loadConfig(const QString &subPath, bool newOne = false);
    KeyConfig parseKeyConfig(DConfig *config);
    GestureConfig parseGestureConfig(DConfig *config);

    QList<KeyConfig> m_keys;
    QList<GestureConfig> m_gestures;
    QMap<QString, DConfig*> m_configs; // Map subPath -> config
    QMap<QString, QString> m_subPathToId; // Map subPath -> id
};
```

**DConfig 映射逻辑**:
*   **KeyConfig**: 映射 `triggerType`, `triggerValue` (作为列表), `hotkeys`, `keyEventFlags` (可选，默认为 Release) 等字段。
*   **GestureConfig**: 映射 `gestureType`, `fingerCount`, `direction`, `triggerType`, `triggerValue` 等字段。

**信号说明**:
*   `keyConfigChanged` / `gestureConfigChanged`: 配置变更时发出
*   `configRemoved`: 配置被删除时发出
*   `keyConfigAdded` / `gestureConfigAdded`: 新配置添加时发出（用于热加载）

### 5.3 输入处理后端

**设计目标**: 分离按键和手势的处理逻辑，实现解耦。

#### 5.3.1 抽象接口

```cpp
// abstractkeyhandler.h
#pragma once
#include <QObject>
#include "core/shortcutconfig.h"

class AbstractKeyHandler : public QObject
{
    Q_OBJECT
public:
    explicit AbstractKeyHandler(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractKeyHandler() = default;

    virtual bool registerKey(const KeyConfig &config) = 0;
    virtual bool unregisterKey(const QString &shortcutId) = 0;

    // Commit pending changes (Wayland only, no-op for X11)
    // Returns true if commit succeeded or no-op, false if commit failed
    virtual bool commit() { return true; }

    // Lock key state operations (X11 only, default no-op for other backends)
    virtual bool getCapsLockState() const { return false; }
    virtual bool getNumLockState() const { return false; }
    virtual void setCapsLockState(bool on) { Q_UNUSED(on); }
    virtual void setNumLockState(bool on) { Q_UNUSED(on); }

signals:
    void keyActivated(const QString &shortcutId);
};

// abstractgesturehandler.h
#pragma once
#include <QObject>
#include "core/shortcutconfig.h"

class AbstractGestureHandler : public QObject
{
    Q_OBJECT
public:
    explicit AbstractGestureHandler(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AbstractGestureHandler() = default;

    virtual bool registerGesture(const GestureConfig &config) = 0;
    virtual bool unregisterGesture(const QString &appId) = 0;

    // Commit pending changes (Wayland only)
    // Returns true if commit succeeded or no-op, false if commit failed
    virtual bool commit() { return true; }

signals:
    void activated(const QString &name);
};
```

**注意**:
*   `AbstractKeyHandler` 增加了 `commit()` 方法用于 Wayland 的批量提交
*   `AbstractKeyHandler` 增加了锁定键状态操作（NumLock/CapsLock），仅 X11 实现
*   信号参数使用 `shortcutId`（即 subPath）而非 `appId`

#### 5.3.2 X11 后端实现

X11 环境下只需要实现按键处理，同时支持锁定键状态查询和设置。

```cpp
// x11keyhandler.h
class X11KeyHandler : public AbstractKeyHandler {
    // 实现 registerKey 使用 xcb_grab_key
    // 实现锁定键状态操作（NumLock/CapsLock）
    bool getCapsLockState() const override;
    bool getNumLockState() const override;
    void setCapsLockState(bool on) override;
    void setNumLockState(bool on) override;
};
```

#### 5.3.3 Wayland 后端实现

Wayland 环境下需要同时实现按键和手势处理，通过 `TreelandShortcutWrapper` 与 Compositor 交互。

```cpp
// treelandshortcutwrapper.h
class TreelandShortcutWrapper : public QWaylandClientExtensionTemplate<TreelandShortcutWrapper>,
                        public QtWayland::treeland_shortcut_manager_v2
{
    Q_OBJECT
public:
    explicit TreelandShortcutWrapper(QObject *parent = nullptr);
    ~TreelandShortcutWrapper() override;

    bool bindKey(const QString &name, const QString &key, int mode, int action);
    bool bindSwipeGesture(const QString &name, int finger, int direction, int action);
    bool bindHoldGesture(const QString &name, int finger, int action);
    bool unbind(const QString &name);
    void commit();
    bool commitAndWait(int timeoutMs = 3000);

    void initProtocol();  // 延迟初始化协议绑定

signals:
    void ready();              // 协议就绪，可以开始注册快捷键
    void protocolInactive();   // 协议断开，需要清理状态
    void activated(const QString &name);
    void commitStatus(bool success);
};

// waylandkeyhandler.h
class WaylandKeyHandler : public AbstractKeyHandler {
    // 实现 registerKey 使用 treeland bind_key
    // 通过 TreelandShortcutWrapper 进行协议交互
};

// waylandgesturehandler.h
class WaylandGestureHandler : public AbstractGestureHandler {
    // 实现 registerGesture 使用 treeland bind_swipe/hold_gesture
    // 逻辑:
    // 如果 config.triggerType == 3 (Action), action = config.triggerValue[0].toInt()
    // 如果 config.triggerType == 1 (Command) 或 2 (App), action = 1 (notify)
    // 收到 activated 事件后，如果 action 为 notify，则发出 gestureActivated 信号
};
```

#### 5.3.4 ShortcutManager 初始化逻辑

`ShortcutManager` 作为顶层协调器，负责创建所有组件并协调 Wayland 协议生命周期：

```cpp
bool ShortcutManager::init()
{
    m_loader->scanForConfigs();
    m_translationManager->init();

    // 创建 Handler
    if (m_isWayland) {
        m_treelandShortcutWrapper = new TreelandShortcutWrapper(this);
        m_keyHandler = new WaylandKeyHandler(m_treelandShortcutWrapper, this);
        m_gestureHandler = new WaylandGestureHandler(m_treelandShortcutWrapper, this);
    } else {
        m_keyHandler = new X11KeyHandler(this);
        m_gestureHandler = nullptr;  // X11 不支持手势
    }

    // 创建业务管理器
    m_keybindingManager = new KeybindingManager(m_loader, m_executor,
         m_translationManager, m_keyHandler, this);
    
    if (m_isWayland) {
        m_gestureManager = new GestureManager(m_loader, m_executor,
             m_translationManager, m_gestureHandler, this);
    }

    if (!registerDBusService()) {
        return false;
    }

    // 处理协议生命周期
    if (m_isWayland) {
        // 先连接信号，确保不会错过 ready 信号
        connect(m_treelandShortcutWrapper, &TreelandShortcutWrapper::ready,
                this, &ShortcutManager::registerAll);
        connect(m_treelandShortcutWrapper, &TreelandShortcutWrapper::protocolInactive,
                this, &ShortcutManager::onProtocolInactive);
        
        // 然后初始化协议
        m_treelandShortcutWrapper->initProtocol();
    } else {
        // X11: 直接注册所有快捷键
        registerAll();
    }

    return true;
}

void ShortcutManager::registerAll()
{
    // 注册所有快捷键
    m_keybindingManager->registerAllShortcuts();

    if (m_gestureManager) {
        // 仅 Wayland
        m_gestureManager->registerAllGestures();
    }

    if (m_isWayland) {
        // 统一提交
        bool success = m_treelandShortcutWrapper->commitAndWait();
        if (success) {
            qInfo() << "All shortcuts and gestures registered successfully";
        } else {
            qWarning() << "Commit failed";
        }
    }
}
```

### 5.4 动作执行 (`ActionExecutor`)

```cpp
// actionexecutor.cpp

void ActionExecutor::execute(const BaseConfig &config) {
    if (config.triggerType == 1) { // Command
        // execute: dde-am --c "triggerValue" (list)
        runCommand(config.triggerValue);
    } else if (config.triggerType == 2) { // App
        // execute: dde-am appId
        runApp(config.triggerValue.first());
    }
    
    // triggerType 3 (Action) is handled by compositor
}
```

## 6. 关键流程时序图

### 6.1 启动与注册流程

```mermaid
sequenceDiagram
    participant Main
    participant SM as ShortcutManager
    participant Loader as ConfigLoader
    participant TM as TranslationManager
    participant Wrapper as TreelandShortcutWrapper
    participant KM as KeybindingManager
    participant GM as GestureManager
    participant KeyHandler as AbstractKeyHandler
    participant GestureHandler as AbstractGestureHandler
    participant DConfig

    Main->>SM: new ShortcutManager()
    Main->>SM: init()
    
    SM->>Loader: scanForConfigs()
    Loader->>DConfig: read configs
    DConfig-->>Loader: return JSON data
    
    SM->>TM: init()
    
    alt Wayland
        SM->>Wrapper: new TreelandShortcutWrapper()
        SM->>KeyHandler: new WaylandKeyHandler(wrapper)
        SM->>GestureHandler: new WaylandGestureHandler(wrapper)
    else X11
        SM->>KeyHandler: new X11KeyHandler()
        Note over SM: gestureHandler = nullptr
    end
    
    SM->>KM: new KeybindingManager(loader, executor, tm, keyHandler)
    
    opt Wayland
        SM->>GM: new GestureManager(loader, executor, tm, gestureHandler)
    end
    
    SM->>SM: registerDBusService()
    
    alt Wayland
        SM->>Wrapper: connect(ready, registerAll)
        SM->>Wrapper: connect(protocolInactive, onProtocolInactive)
        SM->>Wrapper: initProtocol()
        Wrapper-->>SM: signal ready()
    end
    
    SM->>SM: registerAll()
    SM->>KM: registerAllShortcuts()
    
    loop For each KeyConfig
        KM->>KeyHandler: registerKey(config)
        KeyHandler-->>KM: true/false
    end
    
    opt Wayland & GestureManager exists
        SM->>GM: registerAllGestures()
        loop For each GestureConfig
            GM->>GestureHandler: registerGesture(config)
            GestureHandler-->>GM: true/false
        end
    end
    
    opt Wayland
        SM->>Wrapper: commitAndWait()
        Wrapper-->>SM: success/failure
    end
```

### 6.2 按键触发流程 (X11 或 Wayland Notify)

```mermaid
sequenceDiagram
    participant User
    participant OS as X11/Compositor
    participant KeyHandler as AbstractKeyHandler
    participant KM as KeybindingManager
    participant Executor as ActionExecutor
    participant Process as QProcess
    participant DBus as DBus Signal

    User->>OS: Press Keys (Ctrl+Alt+T)
    OS->>KeyHandler: Key Event / Protocol Event (activated)
    KeyHandler->>KeyHandler: Lookup shortcutId by Key/Name
    KeyHandler->>KM: signal keyActivated(shortcutId)
    KM->>KM: Lookup KeyConfig by shortcutId
    
    alt Command / App
        KM->>Executor: execute(KeyConfig)
        Executor->>Process: startDetached(command)
    end
    
    KM->>DBus: emit ShortcutActivated(id, triggerValue)
```

### 6.3 协议断开恢复流程 (Wayland)

```mermaid
sequenceDiagram
    participant Compositor
    participant Wrapper as TreelandShortcutWrapper
    participant SM as ShortcutManager
    participant KM as KeybindingManager
    participant GM as GestureManager

    Compositor->>Wrapper: Protocol disconnected
    Wrapper->>SM: signal protocolInactive()
    SM->>KM: clearState()
    KM->>KM: m_keyConfigsMap.clear()
    SM->>GM: clearState()
    GM->>GM: m_gestureConfigsMap.clear()
    
    Note over Wrapper: Wait for reconnection...
    
    Compositor->>Wrapper: Protocol reconnected
    Wrapper->>SM: signal ready()
    SM->>SM: registerAll()
    Note over SM: Re-register all shortcuts and gestures
```

## 7. 目录结构

```
src/
├── main.cpp                              # 应用入口
├── core/
│   ├── shortcutmanager.cpp/.h            # 服务协调器（顶层）
│   ├── keybindingmanager.cpp/.h          # 快捷键管理器 (DBus: org.deepin.dde.Keybinding1)
│   ├── gesturemanager.cpp/.h             # 手势管理器 (DBus: org.deepin.dde.Gesture1)
│   ├── actionexecutor.cpp/.h             # 动作执行器
│   ├── translationmanager.cpp/.h         # 翻译管理器
│   ├── qkeysequenceconverter.cpp/.h      # Qt按键序列转换器（Qt <-> XKB）
│   └── shortcutconfig.h                  # 配置数据结构定义
├── config/
│   └── configloader.cpp/.h               # DConfig 配置加载器
├── backend/
│   ├── abstractkeyhandler.h              # 按键处理抽象接口
│   ├── abstractgesturehandler.h          # 手势处理抽象接口
│   ├── x11/
│   │   ├── x11keyhandler.cpp/.h          # X11 按键处理实现
│   │   └── x11helper.cpp                 # X11 辅助函数
│   └── wayland/
│       ├── treelandshortcutwrapper.cpp/.h # Treeland 协议封装
│       ├── waylandkeyhandler.cpp/.h      # Wayland 按键处理实现
│       └── waylandgesturehandler.cpp/.h  # Wayland 手势处理实现
└── 3rdparty/
    ├── treeland-shortcut-manager-v2.xml  # Treeland 快捷键协议定义
    └── kde-keystate.xml                  # KDE 按键状态协议定义
```

## 8. DBus 接口设计

### 8.0 服务概览

系统提供两个 DBus 服务：

| 服务 | 服务名称 | 对象路径 | 说明 |
|------|---------|---------|------|
| 快捷键服务 | `org.deepin.dde.Keybinding1` | `/org/deepin/dde/Keybinding1` | 键盘快捷键管理 |
| 手势服务 | `org.deepin.dde.Gesture1` | `/org/deepin/dde/Gesture1` | 手势快捷键管理（仅 Wayland） |

### 8.1 Keybinding1 接口

服务名称: `org.deepin.dde.Keybinding1`
对象路径: `/org/deepin/dde/Keybinding1`
接口名称: `org.deepin.dde.Keybinding1`

#### 8.1.1 数据结构

```cpp
struct ShortcutInfo {
    QString id;                 // 快捷键唯一标识（subPath）
    QString displayName;        // 显示名称
    int category;               // 分类：1-System, 2-App, 3-Custom
    QStringList hotkeys;        // 按键组合列表
    QString localLanguageName;  // 本地化名称
};
// DBus 签名: (ssiass)
```

#### 8.1.2 属性

| 属性名 | 类型 | 读写 | 说明 |
|-------|------|-----|------|
| NumLockState | uint | RW | NumLock 状态 (0=off, 1=on) |
| CapsLockState | uint | RW | CapsLock 状态 (0=off, 1=on) |

#### 8.1.3 查询方法

*   **`ListAllShortcuts`**
    *   **描述**: 获取所有已注册的按键快捷键信息。
    *   **输出**: `a(ssiass)` - ShortcutInfo 数组

*   **`ListShortcutsByApp`**
    *   **描述**: 获取指定应用的所有快捷键。
    *   **输入**: `s` (appId)
    *   **输出**: `a(ssiass)` - ShortcutInfo 数组

*   **`ListShortcutsByCategory`**
    *   **描述**: 获取指定分类的所有快捷键。
    *   **输入**: `i` (category) - 1: System, 2: App, 3: Custom
    *   **输出**: `a(ssiass)` - ShortcutInfo 数组

*   **`GetShortcut`**
    *   **描述**: 获取指定 ID 的快捷键详细信息。
    *   **输入**: `s` (id)
    *   **输出**: `(ssiass)` - ShortcutInfo

*   **`SearchShortcuts`**
    *   **描述**: 根据关键词（名称或按键）搜索快捷键。
    *   **输入**: `s` (keyword)
    *   **输出**: `a(ssiass)` - ShortcutInfo 数组

*   **`LookupConflictShortcut`**
    *   **描述**: 检查按键组合是否已被占用。
    *   **输入**: `s` (hotkey)
    *   **输出**: `(ssiass)` - 冲突的 ShortcutInfo，如果无冲突返回空结构

#### 8.1.4 修改方法

*   **`ModifyHotkeys`**
    *   **描述**: 修改指定快捷键的按键组合。
    *   **输入**: `s` (id), `as` (newHotkeys)
    *   **输出**: `b` (success)

*   **`Disable`**
    *   **描述**: 禁用指定快捷键。
    *   **输入**: `s` (id)
    *   **输出**: `b` (success)

*   **`ReloadConfigs`**
    *   **描述**: 重新扫描和加载配置（用于热加载）。
    *   **输入**: 无
    *   **输出**: 无

*   **`Reset`**
    *   **描述**: 重置所有快捷键为默认值。
    *   **输入**: 无
    *   **输出**: 无

#### 8.1.5 锁定键方法

*   **`GetNumLockState`** / **`SetNumLockState`**
    *   **描述**: 获取/设置 NumLock 状态
    *   **类型**: `uint` (0=off, 1=on)

*   **`GetCapsLockState`** / **`SetCapsLockState`**
    *   **描述**: 获取/设置 CapsLock 状态
    *   **类型**: `uint` (0=off, 1=on)

#### 8.1.6 信号

*   **`ShortcutChanged`**
    *   **参数**: `s` (id), `(ssiass)` (ShortcutInfo)

*   **`ShortcutActivated`**
    *   **参数**: `s` (id), `as` (triggerValue)

*   **`ShortcutRemoved`**
    *   **参数**: `s` (id)

*   **`NumLockStateChanged`** / **`CapsLockStateChanged`**
    *   **参数**: `u` (state: 0=off, 1=on)

### 8.2 Gesture1 接口

服务名称: `org.deepin.dde.Gesture1`
对象路径: `/org/deepin/dde/Gesture1`
接口名称: `org.deepin.dde.Gesture1`

**注意**: 此服务仅在 Wayland 环境下可用。

#### 8.2.1 数据结构

```cpp
struct GestureInfo {
    QString id;                 // 手势唯一标识（subPath）
    QString displayName;        // 显示名称
    int category;               // 分类
    int gestureType;            // 手势类型：1-Swipe, 2-Hold
    int fingerCount;            // 手指数量
    int direction;              // 方向：0-None, 1-Down, 2-Left, 3-Up, 4-Right
    int triggerType;            // 触发类型
    QStringList triggerValue;   // 触发值
    QString localLanguageName;  // 本地化名称
};
// DBus 签名: (ssiiiiiass)
```

#### 8.2.2 方法

*   **`ListAllGestures`**
    *   **描述**: 获取所有手势配置。
    *   **输出**: `a(ssiiiiiass)` - GestureInfo 数组

*   **`ModifyGesture`**
    *   **描述**: 修改指定手势的触发动作。
    *   **输入**: `s` (id), `as` (action)
    *   **输出**: `b` (success)

#### 8.2.3 信号

*   **`GestureInfosChanged`**
    *   **描述**: 手势配置变更时发出
    *   **参数**: 无

*   **`GestureActivated`**
    *   **描述**: 手势触发时发出
    *   **参数**: `s` (id), `as` (triggerValue)

## 9. XDG Desktop Portal 兼容性设计

`xdg-desktop-portal` 的 `GlobalShortcuts` 接口允许沙箱应用（如 Flatpak）注册全局快捷键。Deepin 快捷键服务应作为此 Portal 的后端实现或与其协作。

参考文档: [org.freedesktop.portal.GlobalShortcuts](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.GlobalShortcuts.html)

### 9.1 架构定位

Deepin Keybinding Service 将充当 **Portal Backend** 的实际执行者。

1.  **Portal Frontend (`xdg-desktop-portal`)**: 暴露 `org.freedesktop.portal.GlobalShortcuts` 接口给应用。
2.  **Portal Backend (`xdg-desktop-portal-deepin`)**: 实现 `org.freedesktop.impl.portal.GlobalShortcuts` 接口。它负责与 Deepin Keybinding Service 通信。
3.  **Keybinding Service (`org.deepin.dde.Keybinding1`)**: 提供会话级快捷键注册接口供 Portal Backend 调用。

### 9.2 交互流程

当一个 Flatpak 应用请求注册快捷键时：

1.  **CreateSession**: 应用调用 Portal 的 `CreateSession`。Portal Backend 通知 Keybinding Service 创建一个会话上下文（可选，如果需要隔离）。
2.  **BindShortcuts**: 应用调用 `BindShortcuts`，提供快捷键列表（ID, 描述, 建议按键）。
3.  **User Interaction**: Portal Backend 弹出对话框（使用 Deepin 风格的 UI），向用户展示应用请求的快捷键，并允许用户修改或确认。
4.  **Registration**: 
    *   用户确认后，Portal Backend 调用 Keybinding Service 的 `RegisterSessionShortcut` 接口。
    *   Keybinding Service 将这些快捷键注册到内存中（不持久化到 DConfig），并标记为 "Session" 类型。
5.  **Activation**: 当按键触发时，Keybinding Service 发出 `ShortcutActivated` 信号。Portal Backend 收到信号后，通知 Portal Frontend，进而通知应用。

### 9.3 接口扩展建议

为了支持 Portal，`KeybindingManager` 需要增加对 **Session Shortcuts** 的支持：

*   **存储**: 运行时快捷键仅存储在内存中，不写入 DConfig。
*   **生命周期**: 绑定到 DBus 连接或显式的 Session ID，连接断开或 Session 结束时自动清理。
*   **优先级**: 运行时快捷键应与系统/应用快捷键统一参与冲突检测。

**新增 DBus 方法 (供 xdg-desktop-portal-deepin 调用)**:

*   **`RegisterSessionShortcut`**
    *   **输入**: 
        *   `sessionId` (s): 会话 ID (由 Portal 生成)
        *   `appId` (s): 应用 ID
        *   `shortcuts` (a(ssas)): 快捷键列表 `[ShortcutID, Description, PreferredHotkeys]`
    *   **输出**: `b` (success)

*   **`UnregisterSessionShortcut`**
    *   **输入**: `sessionId` (s)
    *   **输出**: `b` (success)

这样，`xdg-desktop-portal-deepin` 可以简单地作为本服务的客户端，将 Portal 请求转化为本服务的运行时注册调用。
