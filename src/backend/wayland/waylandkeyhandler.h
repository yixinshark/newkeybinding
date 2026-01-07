#pragma once

#include "backend/abstractkeyhandler.h"
#include "treelandwrapper.h"

#include <QMap>
#include <QWaylandClientExtension>

// Forward declarations for Wayland types
struct org_kde_kwin_keystate;

class KeyStateManager : public QObject
{
    Q_OBJECT
public:
    explicit KeyStateManager(QObject *parent = nullptr);
    ~KeyStateManager() override;

    bool initialize();
    bool getCapsLockState() const { return m_capsLockState; }
    bool getNumLockState() const { return m_numLockState; }
    bool isReady() const { return m_ready; }

    static void handleStateChanged(void *data, struct org_kde_kwin_keystate *keystate,
                                   uint32_t key, uint32_t state);

signals:
    void capsLockStateChanged(bool locked);
    void numLockStateChanged(bool locked);
    void ready(); // 当首次收到状态后发出（只发出一次）

private:
    struct org_kde_kwin_keystate *m_keystate = nullptr;
    bool m_capsLockState = false;
    bool m_numLockState = false;
    bool m_ready = false; // 标记是否已收到过状态
};

class WaylandKeyHandler : public AbstractKeyHandler
{
    Q_OBJECT
public:
    explicit WaylandKeyHandler(TreelandWrapper *wrapper, QObject *parent = nullptr);
    ~WaylandKeyHandler() override;

    bool registerKey(const KeyConfig &config) override;
    bool unregisterKey(const QString &appId) override;

    bool getCapsLockState() const override;
    bool getNumLockState() const override;

private slots:
    void onActivated(const QString &name);

private:
    TreelandWrapper *m_wrapper;
    KeyStateManager *m_keyStateManager;
    
    QMap<QString, QString> m_nameToId; // Map binding name -> id
    QMap<QString, QStringList> m_idToNames; // Map id -> list of binding names
};
