#pragma once

#include "backend/abstractgesturehandler.h"

class TreelandShortcutWrapper;

class WaylandGestureHandler : public AbstractGestureHandler
{
    Q_OBJECT
public:
    explicit WaylandGestureHandler(TreelandShortcutWrapper *wrapper, QObject *parent = nullptr);
    ~WaylandGestureHandler() override;

    bool registerGesture(const GestureConfig &config) override;
    bool unregisterGesture(const QString &id) override;
    bool commit() override;

private slots:
    void onActivated(const QString &name);

private:
    TreelandShortcutWrapper *m_wrapper = nullptr;

    QStringList m_bindings; // List of binding names
};
