#include "workspace.hpp"
#include "dock_badge.hpp"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QLocale>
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
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
#ifndef Q_OS_MACOS
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
#endif
    QGuiApplication app(argc, argv);
    app.setOrganizationName("Taxis");
    app.setApplicationName("Ergasis");
    app.setApplicationDisplayName("Ergasis");
#ifndef Q_OS_MACOS
    app.setWindowIcon(QIcon(QStringLiteral(":/ergasis/app-icon.png")));
#endif
#ifdef Q_OS_LINUX
    app.setDesktopFileName(QStringLiteral("ergasis"));
#endif

    auto args = app.arguments();
    const bool startupTest = args.size() >= 3 && args[1] == "--smoke-startup";
    std::optional<QTemporaryDir> isolatedSettings;
    if (startupTest) {
        if (QImage(QStringLiteral(":/ergasis/review-pdf.svg")).isNull()) {
            qCritical("Packaged Ergasis cannot decode SVG icons");
            return 1;
        }
        isolatedSettings.emplace(QDir::temp().filePath("ergasis-startup-XXXXXX"));
        if (!isolatedSettings->isValid())
            return 1;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, isolatedSettings->path());
        args.removeAt(1);
    }
    Workspace workspace;
    bindDockBadge(app, workspace);
    bool openedRequestedProjects = true;
    const auto roots = args.sliced(1);
    for (const auto &root : roots)
        openedRequestedProjects &= workspace.openProject(QUrl::fromLocalFile(QFileInfo(root).absoluteFilePath()));
    if (roots.isEmpty() && workspace.current().isEmpty() && QFileInfo::exists("ergasis.yaml"))
        workspace.openProject(QUrl::fromLocalFile(QDir::currentPath()));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("workspace", &workspace);
    engine.load(QUrl(QStringLiteral("qrc:/ergasis/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (startupTest) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QTimer::singleShot(0, &app, [&] {
            const auto *logo = window ? window->findChild<QObject *>("brandImage") : nullptr;
            if (!logo || logo->property("paintedWidth").toReal() <= 0) {
                qCritical("Packaged Ergasis logo did not load");
                app.exit(1);
                return;
            }
            const bool ready = openedRequestedProjects && window->isVisible()
                && !workspace.tasks().isEmpty() && workspace.projects().size() == roots.size();
            if (ready)
                qInfo("PASS packaged Ergasis window and legacy board opened");
            else
                qCritical("Packaged Ergasis did not show a window with tasks from the legacy board");
            if (!ready || !qEnvironmentVariableIsSet("ERGASIS_SMOKE_KEEP_RUNNING"))
                app.exit(ready ? 0 : 1);
        });
    }
    return app.exec();
}
