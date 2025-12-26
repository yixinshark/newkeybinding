#include "launchcontroller.h"

#include <QDebug>
#include <QDBusInterface>
#include <QProcess>
#include <QStandardPaths>
#include <QFile>
#include <QDir>

LaunchController::LaunchController(QObject *parent)
    : BaseController(parent)
{
}

LaunchController::~LaunchController()
{
}

QStringList LaunchController::supportedActions() const
{
    return {
        "search",
        "tools",
        "messenger",
        "battery",
        "mime"
    };
}

bool LaunchController::execute(const QString &action)
{
    QStringList args = action.split(' ');
    QString cmd = args.takeFirst();

    if (cmd == "search" || cmd == "tools" || cmd == "messenger") {
        showLauncher();
        return true;
    } else if (cmd == "battery") {
        QProcess::startDetached("dde-control-center", {"-m", "power"});
        return true;
    } else if (cmd == "mime" && !args.isEmpty()) {
        launchMime(args.join(' '));
        return true;
    }

    qWarning() << "Unknown launch action:" << action;
    return false;
}

QString LaunchController::actionHelp(const QString &action) const
{
    static const QMap<QString, QString> helpMap = {
        {"search", "Show application launcher/search"},
        {"tools", "Show system tools launcher"},
        {"messenger", "Show messenger launcher"},
        {"battery", "Show battery settings"},
        {"mime", "Launch default application for MIME type"}
    };
    return helpMap.value(action);
}

void LaunchController::showLauncher()
{
    qDebug() << "Showing launcher";
    QDBusInterface interface("org.deepin.dde.Launcher", "/org/deepin/dde/Launcher", "org.deepin.dde.Launcher");
    if (interface.isValid()) {
        interface.call("Show");
    } else {
        qWarning() << "Failed to call Launcher Show";
    }
}

void LaunchController::launchMime(const QString &mimeType)
{
    qDebug() << "Launching default app for MIME:" << mimeType;
    
    // Resolve default desktop file using xdg-mime
    QProcess query;
    query.start("xdg-mime", {"query", "default", mimeType});
    if (!query.waitForFinished()) {
        qWarning() << "Failed to query default app for" << mimeType;
        return;
    }

    QString desktopFile = QString::fromUtf8(query.readAllStandardOutput()).trimmed();
    if (desktopFile.isEmpty()) {
        qWarning() << "No default app found for" << mimeType;
        return;
    }

    // Launch using gio launch if it's a desktop file
    if (desktopFile.endsWith(".desktop")) {
        // Try common paths
        QString fullPath;
        if (QFile::exists("/usr/share/applications/" + desktopFile)) {
            fullPath = "/usr/share/applications/" + desktopFile;
        } else if (QFile::exists(QDir::homePath() + "/.local/share/applications/" + desktopFile)) {
            fullPath = QDir::homePath() + "/.local/share/applications/" + desktopFile;
        }

        if (!fullPath.isEmpty()) {
            QProcess::startDetached("gio", {"launch", fullPath});
            return;
        }
    }
    
    // Fallback: use xdg-open if it's a scheme or if gio launch failed
    if (mimeType.startsWith("x-scheme-handler/")) {
        QString scheme = mimeType.mid(17);
        QProcess::startDetached("xdg-open", {scheme + "://"});
    } else {
        qWarning() << "Failed to resolve and launch desktop file for" << mimeType;
    }
}
