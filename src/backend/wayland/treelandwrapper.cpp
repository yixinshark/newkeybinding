#include "treelandwrapper.h"

#include <QDebug>
#include <QEventLoop>
#include <QTimer>
#include <qlogging.h>

TreelandWrapper::TreelandWrapper()
    : QWaylandClientExtensionTemplate<TreelandWrapper>(1) // version 1
    , QtWayland::treeland_shortcut_manager_v2()
{
    connect(this, &TreelandWrapper::activeChanged, this, [this]() {
        if (isActive()) {
            qDebug() << "TreelandShortcutManager protocol is now active, acquiring...";
            acquire();
            m_boundObject = object();  // Save bound object for session recovery check
            // Defer ready signal to next event loop to avoid QtWayland race condition
            QMetaObject::invokeMethod(this, &TreelandWrapper::ready, Qt::QueuedConnection);
        } else {
            qWarning() << "TreelandShortcutManager protocol is now inactive!";
            m_boundObject = nullptr;
            emit protocolInactive();
        }
    });

    initialize();
}

TreelandWrapper *TreelandWrapper::instance()
{
    static TreelandWrapper s_instance;
    return &s_instance;
}

TreelandWrapper::~TreelandWrapper()
{
    if (isActive()) {
        destroy();
    }
}

bool TreelandWrapper::bindKey(const QString &name, const QString &key, int mode, int action)
{
    if (!isActive()) return false;
    bind_key(name, key, mode, action);
    return true;
}

bool TreelandWrapper::bindSwipeGesture(const QString &name, int finger, int direction, int action)
{
    if (!isActive()) return false;
    bind_swipe_gesture(name, finger, direction, action);
    return true;
}

bool TreelandWrapper::bindHoldGesture(const QString &name, int finger, int action)
{
    if (!isActive()) return false;
    bind_hold_gesture(name, finger, action);
    return true;
}

bool TreelandWrapper::unbind(const QString &name)
{
    if (!isActive()) return false;

    // Check if object changed (session recovery scenario)
    if (object() != m_boundObject) {
        qWarning() << "TreelandWrapper::unbind: object changed, skip unbind for" << name;
        return false;
    }

    QtWayland::treeland_shortcut_manager_v2::unbind(name);
    return true;
}

void TreelandWrapper::commit()
{
    if (!isActive()) return;
    QtWayland::treeland_shortcut_manager_v2::commit();
}

bool TreelandWrapper::commitAndWait(int timeoutMs)
{
    if (!isActive()) return false;

    QEventLoop loop;
    bool success = false;
    bool responded = false;

    auto conn = connect(this, &TreelandWrapper::commitStatus, &loop, [&](bool status) {
        loop.quit();
        success = status;
        responded = true;
        qDebug() << "TreelandWrapper::commitAndWait response:" << status;
    }, Qt::SingleShotConnection);

    QTimer::singleShot(timeoutMs, &loop, [&]() {
        if (!responded) {
            qWarning() << "TreelandWrapper::commitAndWait timeout after" << timeoutMs << "ms";
            loop.quit();
        }
    });

    QtWayland::treeland_shortcut_manager_v2::commit();
    loop.exec();

    //disconnect(conn);
    return success;
}

void TreelandWrapper::treeland_shortcut_manager_v2_activated(const QString &name, uint32_t repeat)
{
    Q_UNUSED(repeat);
    qDebug() << "Treeland Shortcut Manager Activated:" << name << repeat;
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
