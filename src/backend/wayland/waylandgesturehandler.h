#pragma once

#include "backend/abstractgesturehandler.h"
#include "treelandwrapper.h"

#include <QMap>

class WaylandGestureHandler : public AbstractGestureHandler
{
    Q_OBJECT
public:
    explicit WaylandGestureHandler(TreelandWrapper *wrapper, QObject *parent = nullptr);
    ~WaylandGestureHandler() override;

    bool registerGesture(const GestureConfig &config) override;
    bool unregisterGesture(const QString &id) override;
    bool commit() override;

private slots:
    void onActivated(const QString &name);

private:
    TreelandWrapper *m_wrapper;

    QStringList m_bindings; // List of binding names
};
