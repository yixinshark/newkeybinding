#include "waylandkeyhandler.h"
#include "core/shortcutconfig.h"
#include <QDebug>

WaylandKeyHandler::WaylandKeyHandler(TreelandWrapper *wrapper, QObject *parent)
    : AbstractKeyHandler(parent)
    , m_wrapper(wrapper)
{
    connect(m_wrapper, &TreelandWrapper::activated, this, &WaylandKeyHandler::onActivated);
}

WaylandKeyHandler::~WaylandKeyHandler()
{
}

bool WaylandKeyHandler::registerKey(const KeyConfig &config)
{
    if (!m_wrapper) return false;

    if (m_idToNames.contains(config.getId())) {
        unregisterKey(config.getId());
    }

    QStringList bindings;
    bool allSuccess = true;

    for (const QString &hotkey : config.hotkeys) {
        QString name = config.getId() + "_" + hotkey;
        
        // Determine action: if triggerType is Action (3), use value? 
        // But KeyConfig usually maps to Command/App, which means we want 'notify' action (1).
        // If triggerType is Action (3), we might want to pass that action ID to compositor?
        // Design doc says: "WaylandGestureHandler ... 如果 config.triggerType == 3 (Action), action = config.triggerValue[0].toInt()"
        // For KeyHandler, it says "WaylandKeyHandler uses bind_key".
        // And "ActionExecutor ... triggerType 3 (Action) is handled by compositor".
        // So if triggerType is 3, we should bind with that action ID.
        // If triggerType is 1 or 2, we bind with 'notify' (1) and handle execution ourselves.
        
        int action = QtWayland::treeland_shortcut_manager_v2::action_notify; // notify
        if (config.triggerType == (int)TriggerType::Action && !config.triggerValue.isEmpty()) {
             // Try to parse action enum value from string? 
             // Or assumes triggerValue contains the integer value as string?
             // Design doc example for gesture says "action = config.triggerValue[0].toInt()".
             // I'll assume the same for keys.
             bool ok;
             int val = config.triggerValue.first().toInt(&ok);
             if (ok) action = val;
        }

        int defaultMode = QtWayland::treeland_shortcut_manager_v2::keybind_mode_key_release;
        if (m_wrapper->bindKey(name, hotkey, defaultMode, action)) {
            m_nameToId.insert(name, config.getId());
            bindings.append(name);
        } else {
            allSuccess = false;
            qWarning() << "Failed to bind key:" << hotkey << "for" << config.getId();
        }
    }

    if (!bindings.isEmpty()) {
        m_idToNames.insert(config.getId(), bindings);
        m_wrapper->commit();
    }

    return allSuccess;
}

bool WaylandKeyHandler::unregisterKey(const QString &id)
{
    if (!m_idToNames.contains(id)) return false;

    QStringList bindings = m_idToNames.take(id);

    for (const QString &name : bindings) {
        m_wrapper->unbind(name);
        m_nameToId.remove(name);
    }
    m_wrapper->commit();

    return true;
}

void WaylandKeyHandler::onActivated(const QString &name)
{
    qDebug() << "WaylandKeyHandler::onActivated name:" << name;
    // Forward the activation signal to KeybindingManager
    if (m_nameToId.contains(name)) {
        QString id = m_nameToId.value(name);
        qDebug() << "Found registered key:" << id;
        
        emit keyActivated(id);
    }
}
