#pragma once

#include "backend/abstractkeyhandler.h"
#include "treelandwrapper.h"

#include <QMap>

class WaylandKeyHandler : public AbstractKeyHandler
{
    Q_OBJECT
public:
    explicit WaylandKeyHandler(TreelandWrapper *wrapper, QObject *parent = nullptr);
    ~WaylandKeyHandler() override;

    bool registerKey(const KeyConfig &config) override;
    bool unregisterKey(const QString &appId) override;

private slots:
    void onActivated(const QString &name);

private:
    TreelandWrapper *m_wrapper;
    
    QMap<QString, QString> m_nameToId; // Map binding name -> id
    QMap<QString, QStringList> m_idToNames; // Map id -> list of binding names
};
