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
    explicit TreelandWrapper(QObject *parent = nullptr);
    ~TreelandWrapper() override;

    bool bindKey(const QString &name, const QString &key, int mode, int action);
    bool bindSwipeGesture(const QString &name, int finger, int direction, int action);
    bool bindHoldGesture(const QString &name, int finger, int action);
    bool unbind(const QString &name);
    void commit();

signals:
    void activated(const QString &name);
    void commitStatus(bool success);

protected:
    void treeland_shortcut_manager_v2_activated(const QString &name, uint32_t repeat) override;
    void treeland_shortcut_manager_v2_commit_success() override;
    void treeland_shortcut_manager_v2_commit_failure(const QString &name, uint32_t error) override;
};
