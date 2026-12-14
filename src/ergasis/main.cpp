#include "workspace.hpp"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>

#include <optional>

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("QT_QUICK_BACKEND") && !qEnvironmentVariableIsSet("QSG_RHI_BACKEND"))
        qputenv("QT_QUICK_BACKEND", "software");
    QGuiApplication app(argc, argv);
    app.setOrganizationName("Taxis");
    app.setApplicationName("Ergasis");
    app.setApplicationDisplayName("Эргазис");
#ifndef Q_OS_MACOS
    app.setWindowIcon(QIcon(QStringLiteral(":/ergasis/app-icon.png")));
#endif
#ifdef Q_OS_LINUX
    app.setDesktopFileName(QStringLiteral("ergasis"));
#endif

    auto args = app.arguments();
    const bool startupTest = args.size() == 3 && args[1] == "--smoke-startup";
    std::optional<QTemporaryDir> isolatedSettings;
    if (startupTest) {
        isolatedSettings.emplace(QDir::temp().filePath("ergasis-startup-XXXXXX"));
        if (!isolatedSettings->isValid())
            return 1;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, isolatedSettings->path());
        args.removeAt(1);
    }
    Workspace workspace;
    const auto root = args.size() > 1 ? args[1] : QDir::currentPath();
    if (args.size() > 1 || (workspace.current().isEmpty() && QFileInfo::exists(QDir(root).filePath("ergasis.yaml"))))
        workspace.openProject(QUrl::fromLocalFile(QFileInfo(root).absoluteFilePath()));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("workspace", &workspace);
    engine.load(QUrl(QStringLiteral("qrc:/ergasis/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (startupTest) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QTimer::singleShot(0, &app, [&] {
            const bool ready = window && window->isVisible() && !workspace.tasks().isEmpty();
            if (ready)
                qInfo("PASS packaged Ergasis window and legacy board opened");
            else
                qCritical("Packaged Ergasis did not show a window with tasks from the legacy board");
            app.exit(ready ? 0 : 1);
        });
    }
    return app.exec();
}
