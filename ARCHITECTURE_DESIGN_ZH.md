# Deepin 快捷键服务架构设计详细文档

## 1. 简介

本文档提供了新版 Deepin 快捷键服务的全面技术设计。它是实施的蓝图，详细说明了类结构、数据流和具体的技术决策。该服务旨在成为一个强大的、跨平台（X11 和 Wayland）的守护进程，使用基于 DConfig 的动态、应用程序驱动的配置模型来管理全局快捷键。

## 2. 系统架构

该系统建立在模块化架构之上，将配置、核心逻辑、后端抽象和动作执行分离开来。

### 2.1 高级模块

1.  **ConfigManager（配置管理器）**: 处理 DConfig 交互、解析和更新。
2.  **KeybindingCore（快捷键核心）**: 中央协调器。
3.  **BackendAbstraction（后端抽象）**: X11 和 Wayland 的接口。
4.  **ActionExecutor（动作执行器）**: 通过 `QProcess` 处理命令执行（dde-am 执行）。
5.  **TranslationManager（翻译管理器）**: 处理快捷键名称的国际化加载与翻译。

### 2.1.1 跨平台按键名称处理

为了屏蔽 X11 和 Wayland 的差异，系统内部统一使用 **Qt 标准按键名称**（QKeySequence PortableText 格式）。

*   **Wayland**: 直接使用 Qt 标准名称与 Compositor 交互（协议要求）。
*   **X11**: 在 `X11KeyHandler` 中使用 `QKeySequenceConverter` 将 Qt 标准名称转换为 XKB 格式（如 `Meta+D` -> `<Super>d`），然后再调用 XCB 接口进行抓取。

#### 模块图

```mermaid
graph TD
    subgraph "Configuration Module"
        ConfigLoader[Config Loader]
        DConfig[DConfig Manager]
        ConfigLoader --> DConfig
    end

    subgraph "Core Module"
        Manager[Keybinding Manager]
        Registry[Shortcut Registry]
        Manager --> Registry
    end

    subgraph "Backend Module"
        AbstractKey[Abstract Key Handler]
        AbstractGesture[Abstract Gesture Handler]
        X11Key[X11 Key Backend]
        WaylandKey[Wayland Key Backend]
        WaylandGesture[Wayland Gesture Backend]
        
        AbstractKey <--> X11Key
        AbstractKey <--> WaylandKey
        AbstractGesture <--> WaylandGesture
    end

    subgraph "Action Module"
        Executor[Action Executor]
    end

    ConfigLoader -->|Updates| Manager
    Manager -->|Controls| AbstractKey
    Manager -->|Controls| AbstractGesture
    AbstractKey -->|Signals Event| Manager
    Manager -->|Triggers| Executor
```

### 2.2 类结构

```mermaid
classDiagram
    class KeybindingManager {
        +init()
        +loadConfigs()
        +reloadConfig(QString appId)
        -handleKeyActivated(QString appId, QString triggerValue)
    }

    class ConfigLoader {
        +scanForConfigs()
        +getAllConfigs() LoadedConfigs
    }

    class AbstractKeyHandler {
        <<interface>>
        +registerKey(KeyConfig config)
        +unregisterKey(QString appId)
        signal keyActivated(QString appId, QString triggerValue)
    }

    class AbstractGestureHandler {
        <<interface>>
        +registerGesture(GestureConfig config)
        +unregisterGesture(QString appId)
    }

    class X11KeyHandler {
        +registerKey()
        +unregisterKey()
        -xcb_grab_key()
    }

    class WaylandKeyHandler {
        +registerKey()
        +unregisterKey()
        -bind_key()
    }

    class WaylandGestureHandler {
        +registerGesture()
        +unregisterGesture()
        -bind_swipe_gesture()
        -bind_hold_gesture()
    }

    class ActionExecutor {
        +execute(BaseConfig config)
        -runCommand(QString cmd)
        -runApp(QString appId)
    }

    KeybindingManager --> ConfigLoader
    KeybindingManager --> AbstractKeyHandler
    KeybindingManager --> AbstractGestureHandler
    KeybindingManager --> ActionExecutor
    AbstractKeyHandler <|-- X11KeyHandler
    AbstractKeyHandler <|-- WaylandKeyHandler
    AbstractGestureHandler <|-- WaylandGestureHandler
```

## 3. 配置格式规范

### 3.1 应用/系统提供快捷键配置dconfig文件

应用提供快捷键配置，每个快捷键提供一个dconfig配置，要求如下：

**配置文件字段说明：**

- `appId`: 应用程序Id

- `displayName`: 快捷键显示名称字段。
  - `value`: **快捷键的逻辑名称**（同一应用下唯一）。该值将作为翻译的逻辑Key，由快捷键服务通过 QM 文件转换为本地化名称。
  - `name`: 字段本身的描述名称，用于配置工具展示。
  - `description`: 字段含义的详细描述。

- `hotkeys`: 按键组合列表，支持配置多个，如 `["Meta+L", "Meta+R"]`。**强烈推荐使用 Qt 标准按键名称**（如 `Meta+D`, `Volume Mute`），避免使用 XKB 格式（如 `<Super>D`, `XF86AudioMute`）。

- `triggerType`: 行为触发类型，枚举：command：1，app：2，action：3（ treeland协议中定义）

- `triggerValue`: 快捷键触发行为值，command：/path/to/exe --args，/path/to/sh --args，app：deepin-editor

  如果是command的话，**二进制和参数分开写**，如：["/path/to/exe","arg1","arg2","arg..."]

- `category`: 快捷键分类（system/app/custom，对应1,2,3）

- `enabled`: 是否启用（默认true，可供overrided）

- `modifiable`: 用户是否可以修改（应用提供配置默认true，系统快捷键不可修改的为false，如果不可修改，则不需要监听配置文件的变化）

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
      "description": "provide shutcut app id",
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
      "description": "provide shutcut app id",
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
3. 文件名统一为org.deepin.shutcut.json

**如**：/usr/share/dsg/configs/org.deepin.dde.keybinding/deepin-mail.shortcut.aaa/org.deepin.shutcut.json

/usr/share/dsg/configs/org.deepin.dde.keybinding/deepin-mail.gesture.xxx/org.deepin.shutcut.json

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



## 5. 详细组件设计与实现参考

### 5.1 核心数据结构

```cpp
// shortcutconfig.h
#pragma once
#include <QString>
#include <QStringList>

// 基础配置信息
// 基础配置信息
struct BaseConfig {
    QString appId;          // 应用程序 ID
    QString displayName;    // 本地化名称
    bool enabled;
    bool modifiable;
    int triggerType;        // 1: Command, 2: App, 3: Action
    QStringList triggerValue; // Command args, AppID, or Action Enum Value (as string list)
    int category;           // 1: System, 2: App, 3: Custom
};

// 键盘快捷键配置
struct KeyConfig : public BaseConfig {
    QStringList hotkeys;    // 按键组合列表

    bool isValid() const { return !appId.isEmpty() && !hotkeys.isEmpty(); }
};

// 手势快捷键配置
struct GestureConfig : public BaseConfig {
    int gestureType;        // 1: Swipe, 2: Hold
    int fingerCount;
    int direction;          // 0: None, 1: Down, 2: Left, 3: Up, 4: Right

    bool isValid() const { return !appId.isEmpty() && gestureType > 0 && fingerCount > 0; }
};
```

### 5.2 配置系统 (`ConfigLoader`)

**职责**: 负责从 DConfig 读取配置，并将其转换为 `KeyConfig` 或 `GestureConfig` 结构体。

**扫描路径**:
*   `/usr/share/dsg/configs/org.deepin.dde.keybinding/`
*   子目录格式: `appId.shortcut.xxx` 或 `appId.gesture.xxx`
*   文件名: `org.deepin.shutcut.json`

```cpp
// configloader.h
#pragma once
#include <QObject>
#include <QMap>
#include "shortcutconfig.h"
#include "dconfigmanager.h" 

struct LoadedConfigs {
    QList<KeyConfig> keys;
    QList<GestureConfig> gestures;
};

class ConfigLoader : public QObject {
    Q_OBJECT
public:
    explicit ConfigLoader(QObject *parent = nullptr);
    
    // 初始化扫描
    void scanForConfigs();
    
    // 获取所有已加载的配置
    LoadedConfigs getAllConfigs() const;

signals:
    // 当配置发生变化时发出
    void keyConfigChanged(const KeyConfig &config);
    void gestureConfigChanged(const GestureConfig &config);
    void configRemoved(const QString &appId);

private:
    // ... 内部实现细节 ...
};
```

**DConfig 映射逻辑**:
*   **KeyConfig**: 映射 `triggerType`, `triggerValue` (作为列表), `hotkeys` 等字段。
*   **GestureConfig**: 映射 `gestureType`, `fingerCount`, `direction`, `triggerType`, `triggerValue` 等字段。

### 5.3 输入处理后端

**设计目标**: 分离按键和手势的处理逻辑，实现解耦。

#### 5.3.1 抽象接口

```cpp
// abstractkeyhandler.h
#pragma once
#include <QObject>
#include "shortcutconfig.h"

class AbstractKeyHandler : public QObject {
    Q_OBJECT
public:
    virtual bool registerKey(const KeyConfig &config) = 0;
    virtual bool unregisterKey(const QString &appId) = 0;
signals:
    void keyActivated(const QString &appId, const QString &triggerValue);
};

// abstractgesturehandler.h
#pragma once
#include <QObject>
#include "shortcutconfig.h"

class AbstractGestureHandler : public QObject {
    Q_OBJECT
public:
    virtual bool registerGesture(const GestureConfig &config) = 0;
    virtual bool unregisterGesture(const QString &appId) = 0;
};
```

#### 5.3.2 X11 后端实现

X11 环境下只需要实现按键处理。

```cpp
// x11keyhandler.h
class X11KeyHandler : public AbstractKeyHandler {
    // ... 实现 registerKey 使用 xcb_grab_key ...
};
```

#### 5.3.3 Wayland 后端实现

Wayland 环境下需要同时实现按键和手势处理。

```cpp
// waylandkeyhandler.h
class WaylandKeyHandler : public AbstractKeyHandler {
    // ... 实现 registerKey 使用 treeland bind_key ...
};

// waylandgesturehandler.h
class WaylandGestureHandler : public AbstractGestureHandler {
    // ... 实现 registerGesture 使用 treeland bind_swipe/hold_gesture ...
    // 逻辑:
    // 如果 config.triggerType == 3 (Action), action = config.triggerValue[0].toInt()
    // 如果 config.triggerType == 1 (Command) 或 2 (App), action = 1 (notify)
    // 收到 activated 事件后，如果 action 为 notify，则发出 gestureActivated 信号
};
```

**Manager 初始化逻辑**:
```cpp
void KeybindingManager::init() {
    if (isWayland) {
        m_keyHandler = new WaylandKeyHandler();
        m_gestureHandler = new WaylandGestureHandler();
    } else {
        m_keyHandler = new X11KeyHandler();
        m_gestureHandler = nullptr; // X11 不支持手势
    }
}
```

### 5.4 动作执行 (`ActionExecutor`)

```cpp
// actionexecutor.cpp

void ActionExecutor::execute(const BaseConfig &config) {
    if (config.triggerType == 1) { // Command
        // execute: dde-am --exec "triggerValue" (list)
        // config.triggerValue 是 QStringList，例如 ["/path/to/exe", "arg1", "arg2"]
        runCommand(config.triggerValue);
    } else if (config.triggerType == 2) { // App
        // execute: dde-am --start "triggerValue" (first element)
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
    participant Manager as KeybindingManager
    participant Loader as ConfigLoader
    participant KeyHandler as AbstractKeyHandler
    participant GestureHandler as AbstractGestureHandler
    participant DConfig

    Main->>Manager: init()
    Manager->>KeyHandler: create(X11/Wayland)
    Manager->>GestureHandler: create(Wayland only)
    Manager->>Loader: scanForConfigs()
    Loader->>DConfig: read configs
    DConfig-->>Loader: return JSON data
    Loader-->>Manager: return LoadedConfigs (keys, gestures)
    
    loop For each KeyConfig
        Manager->>KeyHandler: registerKey(config)
        alt Success
            KeyHandler-->>Manager: true
        else Conflict
            KeyHandler-->>Manager: false
            Manager->>Manager: logError()
        end
    end

    loop For each GestureConfig
        opt If GestureHandler exists
            Manager->>GestureHandler: registerGesture(config)
        end
    end
```

### 6.2 按键触发流程 (X11 或 Wayland Notify)

```mermaid
sequenceDiagram
    participant User
    participant OS as X11/Compositor
    participant KeyHandler as AbstractKeyHandler
    participant Manager as KeybindingManager
    participant Executor as ActionExecutor
    participant Process as QProcess

    User->>OS: Press Keys (Ctrl+Alt+T)
    OS->>KeyHandler: Key Event / Protocol Event (activated)
    KeyHandler->>KeyHandler: Lookup AppID by Key/Name
    KeyHandler->>Manager: signal keyActivated(appId, triggerValue)
    Manager->>Manager: Lookup KeyConfig by AppID
    Manager->>Executor: execute(KeyConfig)
    
    alt Command / App
        Executor->>Process: startDetached(command)
    end
```

## 7. 目录结构

```
src/
├── main.cpp
├── core/
│   ├── keybindingmanager.cpp
│   ├── keybindingmanager.h
│   ├── actionexecutor.cpp
│   ├── actionexecutor.h
│   └── shortcutconfig.h
├── config/
│   ├── configloader.cpp
│   ├── configloader.h
│   └── dconfigmanager.cpp/.h (Existing)
├── backend/
│   ├── abstractkeyhandler.h
│   ├── x11/
│   │   ├── x11keyhandler.cpp
│   │   └── x11keyhandler.h
│   └── wayland/
│       ├── waylandkeyhandler.cpp
│       └── waylandkeyhandler.h
└── 3rdparty/
    └── treeland-shortcut-manager-v2.xml
```

## 8. DBus 接口设计

服务名称: `org.deepin.dde.Keybinding1`
对象路径: `/org/deepin/dde/Keybinding1`
接口名称: `org.deepin.dde.Keybinding1`

### 8.1 方法

#### 8.1.1 查询接口

*   **`ListAllShortcuts`**
    *   **描述**: 获取所有已注册的按键快捷键信息。
    *   **输出**: `a(sssiasb)` - 结构体数组 `[AppId, DisplayName, Hotkeys(comma-separated), TriggerType, TriggerValue(list), Enabled]`

*   **`ListAllGestures`**
    *   **描述**: 获取所有手势配置。
    *   **输出**: `a(ssiiiib)` - 结构体数组 `[AppId, DisplayName, GestureType, FingerCount, Direction, TriggerType, TriggerValue(list), Enabled]`
    *   **注意**: `TriggerValue` 为 `as` 类型。

*   **`GetShortcut`**
    *   **描述**: 获取指定 AppId 的快捷键详细信息。
    *   **输入**: `s` (appId)
    *   **输出**: `(sssiasib)` - `[AppId, DisplayName, Hotkeys, TriggerType, TriggerValue, Category, Modifiable]`

*   **`QueryShortcutsByApp`**
    *   **描述**: 获取指定应用的所有快捷键。
    *   **输入**: `s` (appId)
    *   **输出**: `a(sssiasb)` - 结构体数组

*   **`QueryShortcutsByCategory`**
    *   **描述**: 获取指定分类的所有快捷键。
    *   **输入**: `i` (category) - 1: System, 2: App, 3: Custom
    *   **输出**: `a(sssiasb)` - 结构体数组

*   **`SearchShortcuts`**
    *   **描述**: 根据关键词（名称或按键）搜索快捷键。
    *   **输入**: `s` (keyword)
    *   **输出**: `a(sssiasb)` - 结构体数组

#### 8.1.2 修改接口

*   **`ModifyHotkeys`**
    *   **描述**: 修改指定快捷键的按键组合。
    *   **输入**: 
        *   `appId` (s): 应用程序 ID
        *   `newHotkeys` (as): 新的按键组合列表
    *   **输出**: `b` (success)

*   **`ModifyGesture`**
    *   **描述**: 修改指定手势配置。
    *   **输入**: 
        *   `appId` (s): 应用程序 ID
        *   `gestureType` (i): 手势类型
        *   `fingerCount` (i): 手指数量
        *   `direction` (i): 方向
        *   `triggerType` (i): 触发类型
        *   `triggerValue` (as): 触发值列表
    *   **输出**: `b` (success)

*   **`ResetHotkeys`**
    *   **描述**: 重置指定快捷键为默认值。
    *   **输入**: `s` (appId)
    *   **输出**: `b` (success)

*   **`SetEnabled`**
    *   **描述**: 启用/禁用快捷键。
    *   **输入**: `s` (appId), `b` (enabled)
    *   **输出**: `b` (success)

#### 8.1.3 辅助接口

*   **`LookupConflict`**
    *   **描述**: 检查按键组合是否已被占用。
    *   **输入**: `s` (hotkey)
    *   **输出**: `s` (conflictingAppId) - 如果无冲突返回空字符串。

### 8.2 信号

*   **`ShortcutChanged`**
    *   **参数**: `s` (appId), `as` (newHotkeys)

*   **`ShortcutActivated`**
    *   **参数**: `s` (appId), `as` (triggerValue)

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
