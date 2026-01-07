#include <QGuiApplication>
#include <QDBusConnection>
#include <QDebug>

#include "core/keybindingmanager.h"
#include "core/gesturemanager.h"
#include "core/actionexecutor.h"
#include "config/configloader.h"
#include "core/translationmanager.h"

int main(int argc, char *argv[])
{
    // Use QGuiApplication instead of QCoreApplication
    // because Wayland backend needs access to QNativeInterface::QWaylandApplication
    QGuiApplication a(argc, argv);
    a.setOrganizationName("deepin");
    a.setApplicationName("dde-shortcut-manager");

    // Create shared components
    auto *loader = new ConfigLoader(&a);
    loader->scanForConfigs();

    // Check for --list parameter
    if (a.arguments().contains("--list")) {
        loader->dumpConfigs();
        delete loader;
        return 0;
    }

    auto *executor = new ActionExecutor(&a);
    auto *translationManager = new TranslationManager(&a);
    translationManager->init();

    // Create KeybindingManager with shared components
    auto *keyManager = new KeybindingManager(loader, executor, translationManager, &a);
    keyManager->init();

    // Register DBus services
    QDBusConnection connection = QDBusConnection::sessionBus();
    // Register Keybinding service
    if (!connection.registerService("org.deepin.dde.Keybinding1")) {
        qCritical() << "Failed to register DBus service org.deepin.dde.Keybinding1";
        return 1;
    }

    if (!connection.registerObject("/org/deepin/dde/Keybinding1", keyManager,
                                   QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals | 
                                   QDBusConnection::ExportAllProperties)) {
        qCritical() << "Failed to register DBus object for Keybinding1";
        return 1;
    }

    qInfo() << "Deepin Keybinding Service started.";

    // Create GestureManager with shared components
    if (qgetenv("XDG_SESSION_TYPE").toLower() == "wayland") {
        auto *gestureManager = new GestureManager(loader, executor, translationManager, &a);
        gestureManager->init();

        // Register Gesture service
        if (!connection.registerService("org.deepin.dde.Gesture1")) {
            qCritical() << "Failed to register DBus service org.deepin.dde.Gesture1";
            return 1;
        }

        if (!connection.registerObject("/org/deepin/dde/Gesture1", gestureManager,
                                   QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals)) {
            qCritical() << "Failed to register DBus object for Gesture1";
            return 1;
        }

        qInfo() << "Deepin Gesture Service started.";
    }

    return a.exec();
}
