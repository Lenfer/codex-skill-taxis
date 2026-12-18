#pragma once
#include "workspace.hpp"
#include <QGuiApplication>

inline void bindDockBadge(QGuiApplication &app, Workspace &workspace)
{
#ifdef Q_OS_MACOS
    const auto update = [&app, &workspace] { app.setBadgeNumber(workspace.totalUnreadCount()); };
    QObject::connect(&workspace, &Workspace::changed, &app, update);
    update();
#endif
}
