#include "treelandwrapper.h"
#include <QDebug>

TreelandWrapper::TreelandWrapper(QObject *parent)
    : QWaylandClientExtensionTemplate<TreelandWrapper>(1) // version 1
    , QtWayland::treeland_shortcut_manager_v2()
{
    setParent(parent);
    initialize();
    
    if (!isInitialized()) {
        qWarning() << "TreelandShortcutManager protocol not available";
    } else {
        // Acquire the manager
        acquire();
    }
}

TreelandWrapper::~TreelandWrapper()
{
    if (isInitialized()) {
        destroy();
    }
}

bool TreelandWrapper::bindKey(const QString &name, const QString &key, int mode, int action)
{
    if (!isInitialized()) return false;
    bind_key(name, key, mode, action);
    return true;
}

bool TreelandWrapper::bindSwipeGesture(const QString &name, int finger, int direction, int action)
{
    if (!isInitialized()) return false;
    bind_swipe_gesture(name, finger, direction, action);
    return true;
}

bool TreelandWrapper::bindHoldGesture(const QString &name, int finger, int action)
{
    if (!isInitialized()) return false;
    bind_hold_gesture(name, finger, action);
    return true;
}

bool TreelandWrapper::unbind(const QString &name)
{
    if (!isInitialized()) return false;
    QtWayland::treeland_shortcut_manager_v2::unbind(name);
    return true;
}

void TreelandWrapper::commit()
{
    if (!isInitialized()) return;
    QtWayland::treeland_shortcut_manager_v2::commit();
}

void TreelandWrapper::treeland_shortcut_manager_v2_activated(const QString &name, uint32_t repeat)
{
    Q_UNUSED(repeat);
    emit activated(name);
}

void TreelandWrapper::treeland_shortcut_manager_v2_commit_success()
{
    emit commitStatus(true);
}

void TreelandWrapper::treeland_shortcut_manager_v2_commit_failure(const QString &name, uint32_t error)
{
    qWarning() << "Treeland Shortcut Manager Commit Failed:" << name << "Error:" << error;
    emit commitStatus(false);
}
