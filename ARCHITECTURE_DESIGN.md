# Detailed Architecture Design for Deepin Keybinding Service

## 1. Introduction

This document provides a comprehensive technical design for the new Deepin Keybinding Service. It serves as a blueprint for implementation, detailing class structures, data flows, and specific technical decisions. The service is designed to be a robust, cross-platform (X11 and Wayland) daemon that manages global shortcuts using a dynamic, application-driven configuration model via DConfig.

## 2. System Architecture

The system is built on a modular architecture separating configuration, core logic, backend abstraction, and action execution.

### 2.1 High-Level Modules

1.  **ConfigManager**: Handles DConfig interactions, parsing, and updates.
2.  **KeybindingCore**: The central orchestrator.
3.  **BackendAbstraction**: Interfaces for X11 and Wayland.
4.  **ActionExecutor**: Handles command execution via `QProcess`.

#### Module Diagram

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
        Abstract[Abstract Key Handler]
        X11[X11 Backend]
        Wayland[Wayland Backend]
        Abstract <--> X11
        Abstract <--> Wayland
    end

    subgraph "Action Module"
        Executor[Action Executor]
    end

    ConfigLoader -->|Updates| Manager
    Manager -->|Controls| Abstract
    Abstract -->|Signals Event| Manager
    Manager -->|Triggers| Executor
```

### 2.2 Class Structure

    class KeybindingManager {
        +init()
        +loadConfigs()
        +reloadConfig(QString appId)
        -handleShortcutActivated(QString id)
    }

    class ConfigLoader {
        +scanForConfigs()
        +watchForChanges()
        +getShortcutConfig(QString id)
    }

    class AbstractKeyHandler {
        <<interface>>
        +registerShortcut(QString id, QString keystroke)
        +unregisterShortcut(QString id)
        +regrabAll()
        signal shortcutActivated(QString id)
    }

    class X11KeyHandler {
        +registerShortcut()
        +unregisterShortcut()
        -xcb_grab_key()
    }

    class WaylandKeyHandler {
        +registerShortcut()
        +unregisterShortcut()
        -hyprland_global_shortcuts_v1_register_shortcut()
    }

    class ActionExecutor {
        +execute(Action action)
        -runCommand(QString cmd)
        -runDBus(QString service, QString path, QString interface, QString method)
        -runDesktop(QString desktopFile)
    }

    KeybindingManager --> ConfigLoader
    KeybindingManager --> AbstractHandler
    KeybindingManager --> ActionExecutor
    AbstractHandler <|-- X11KeyHandler
    AbstractHandler <|-- WaylandKeyHandler
```

## 3. Detailed Component Design

### 3.1 Configuration System (`ConfigLoader` & `DConfig`)

**Responsibility**: Discover, read, and monitor application keybinding configurations.

**Data Structure**:
```cpp
struct ShortcutConfig {
    QString id;             // Unique ID (e.g., "com.deepin.terminal.toggle")
    QString appName;
    QString displayName;    // Localized
    QString hotkey;         // e.g., "<Control><Alt>T"
    QString actionType;     // "command", "dbus", "desktop"
    QString actionValue;    // The actual command or path
    bool enabled;
    bool modifiable;
};
```

**Workflow**:
1.  **Discovery**: Scan `/usr/share/dsg/configs/` (or specified DConfig path) for keybinding meta-files.
2.  **Parsing**: Use `DConfigManager` (existing helper) to read keys like `hotkey`, `action`, `enabled`.
3.  **Monitoring**: Connect to `DConfigManager::valueChanged` signal. When a `hotkey` changes, `KeybindingManager` updates the backend registration.

### 3.2 Key Handling Backend (`AbstractKeyHandler`)

**Interface**:
```cpp
class AbstractKeyHandler : public QObject {
    Q_OBJECT
public:
    virtual bool registerShortcut(const QString &id, const QString &keystroke) = 0;
    virtual bool unregisterShortcut(const QString &id) = 0;

signals:
    void shortcutActivated(const QString &id); // Emitted when key is pressed
};
```

#### 3.2.1 X11 Backend (`X11KeyHandler`)
*   **Mechanism**: `xcb_grab_key` on Root Window.
*   **Implementation Details**:
    *   Maintain a map: `QMap<QPair<int, int>, QString> m_grabbedKeys;` (KeyCode+Mods -> ShortcutID).
    *   Use `X11KeyGrabber` (existing) to handle low-level XCB events.
    *   On `XCB_KEY_PRESS`, look up the ID in the map and emit `shortcutActivated(id)`.

#### 3.2.2 Wayland Backend (`WaylandKeyHandler`)
*   **Mechanism**: `hyprland-global-shortcuts-v1` protocol.
*   **Implementation Details**:
    *   **Registry**: Bind to `hyprland_global_shortcuts_manager_v1`.
    *   **Registration**:
        ```cpp
        // Pseudo-code for registering
        zhyprland_global_shortcuts_manager_v1_register_shortcut(manager, 
            id.toUtf8().constData(), 
            app_id.toUtf8().constData(), 
            description.toUtf8().constData(), 
            keystroke.toUtf8().constData());
        ```
    *   **Event Handling**: Handle the `pressed` event from the protocol object. Map the protocol object back to the ShortcutID and emit `shortcutActivated(id)`.

### 3.3 Action Execution (`ActionExecutor`)

**Responsibility**: Execute the action associated with a triggered shortcut using `QProcess`.

**Method**: `void execute(const ShortcutConfig &config)`

#### 3.3.1 Command Execution
*   **Input**: `action` field contains a raw command (e.g., `/usr/bin/deepin-terminal`).
*   **Implementation**:
    ```cpp
    QProcess::startDetached(config.actionValue);
    ```

#### 3.3.2 DBus Execution
*   **Input**: `action` field contains a DBus call string.
*   **Requirement**: Use `dbus-send` via `QProcess`.
*   **Format**: `dbus-send --print-reply --dest=<dest> <path> <interface>.<method> [args...]`
*   **Implementation**:
    ```cpp
    QStringList args;
    args << "--print-reply" << QString("--dest=%1").arg(service) << path << method;
    // Add arguments if any
    QProcess::startDetached("dbus-send", args);
    ```
    *Note: While `QDBusInterface` is more native, using `dbus-send` via `QProcess` was explicitly requested for consistency or specific environment handling.*

#### 3.3.3 Desktop File Execution
*   **Input**: `action` field contains a path to a `.desktop` file.
*   **Requirement**: Use `dde-am` (Deepin Application Manager) to launch.
*   **Implementation**:
    ```cpp
    QStringList args;
    args << config.actionValue; // Path to .desktop file
    QProcess::startDetached("dde-am", args);
    ```

## 4. Data Flow

### 4.1 Initialization
1.  `main()` initializes `KeybindingManager`.
2.  `KeybindingManager` detects session type (X11/Wayland) and creates `X11KeyHandler` or `WaylandKeyHandler`.
3.  `ConfigLoader` scans for all available shortcut configs.
4.  For each config:
    *   `KeybindingManager` stores it in `m_shortcuts`.
    *   Calls `backend->registerShortcut(id, hotkey)`.

### 4.2 Runtime Update (User changes hotkey)
1.  User changes hotkey in Control Center -> DConfig value updates.
2.  `ConfigLoader` receives `valueChanged`.
3.  `KeybindingManager`:
    *   Calls `backend->unregisterShortcut(id)` (with old key).
    *   Updates internal config.
    *   Calls `backend->registerShortcut(id, newKey)`.

### 4.3 Triggering a Shortcut
1.  User presses keys (e.g., `Ctrl+Alt+T`).
2.  **Backend** detects press:
    *   **X11**: `xcb_key_press` -> lookup ID -> emit `shortcutActivated(id)`.
    *   **Wayland**: Compositor sends `pressed` event -> emit `shortcutActivated(id)`.
3.  `KeybindingManager` receives signal.
4.  Looks up `ShortcutConfig` by ID.
5.  Calls `ActionExecutor::execute(config)`.
6.  `ActionExecutor` spawns `QProcess` (dbus-send, dde-am, or raw command).

## 5. Error Handling & Edge Cases

*   **Invalid Hotkey**: If `hotkey` string is invalid, log error and skip registration.
*   **Conflict**:
    *   **X11**: `xcb_grab_key` may fail with `BadAccess`. Catch this error (via X11 error handler) and report conflict.
    *   **Wayland**: The compositor might reject the shortcut. Handle protocol error events.
*   **Missing Executables**: `QProcess` failure (e.g., `dde-am` not found) should be logged.

## 6. Directory Structure (Proposed)

```
src/
├── main.cpp
├── core/
│   ├── keybindingmanager.cpp/.h
│   ├── actionexecutor.cpp/.h
│   └── shortcutconfig.h
├── config/
│   ├── configloader.cpp/.h
│   └── dconfigmanager.cpp/.h (Existing)
├── backend/
│   ├── abstractkeyhandler.h
│   ├── x11/
│   │   └── x11keyhandler.cpp/.h
│   └── wayland/
│       └── waylandkeyhandler.cpp/.h
└── 3rdparty/
    └── hyprland-global-shortcuts-v1.xml
```
