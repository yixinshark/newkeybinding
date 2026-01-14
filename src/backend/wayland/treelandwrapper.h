#pragma once

#include <QObject>
#include <cstdint>
#include <QWaylandClientExtension>

#include "qwayland-treeland-shortcut-manager-v2.h"

class TreelandWrapper : public QWaylandClientExtensionTemplate<TreelandWrapper>,
                        public QtWayland::treeland_shortcut_manager_v2
{
    Q_OBJECT
public:
    static TreelandWrapper *instance();
    ~TreelandWrapper() override;

    // Delete copy/move to enforce singleton
    TreelandWrapper(const TreelandWrapper &) = delete;
    TreelandWrapper &operator=(const TreelandWrapper &) = delete;

    bool bindKey(const QString &name, const QString &key, int mode, int action);
    bool bindSwipeGesture(const QString &name, int finger, int direction, int action);
    bool bindHoldGesture(const QString &name, int finger, int action);
    bool unbind(const QString &name);
    void commit();
    bool commitAndWait(int timeoutMs = 3000);

signals:
    void ready();              // Protocol ready, can start registering shortcuts
    void protocolInactive();   // Protocol disconnected, need to clear state
    void activated(const QString &name);
    void commitStatus(bool success);

protected:
    void treeland_shortcut_manager_v2_activated(const QString &name, uint32_t repeat) override;
    void treeland_shortcut_manager_v2_commit_success() override;
    void treeland_shortcut_manager_v2_commit_failure(const QString &name, uint32_t error) override;

private:
    explicit TreelandWrapper();

    struct ::treeland_shortcut_manager_v2 *m_boundObject = nullptr;  // Track bound object for session recovery
};
