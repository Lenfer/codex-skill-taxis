#pragma once

void checkTableReadAggregate(QQuickItem *scene, Workspace &workspace, qint64 primaryCount, qint64 otherCount)
{
    const auto verify = [&](const QString &name, qint64 expected) {
        bool found = false;
        for (const auto &entry : workspace.projects()) {
            const auto row = entry.toMap();
            if (row.value("name") != name) continue;
            found = true;
            check(row.value("unreadCount").toLongLong() == expected, "project aggregate count");
        }
        if (name == "Other" && !found && expected == 0) return;
        check(found, "project aggregate missing");
        auto *badge = needItem(scene, "projectUnread-" + name);
        check(badge->isVisible() == (expected > 0), "sidebar aggregate visibility");
        if (expected > 0)
            check(needItem(badge, "projectUnreadNumber")->property("text").toString() == QString::number(expected),
                  "sidebar aggregate number");
    };
    verify("Primary", primaryCount);
    verify("Other", otherCount);
    const auto total = primaryCount + otherCount;
    check(workspace.totalUnreadCount() == total, "total aggregate count");
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() == "cocoa") {
        const auto send = [](id target, const char *method) {
            return reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(target, sel_registerName(method));
        };
        const auto app = send(reinterpret_cast<id>(objc_getClass("NSApplication")), "sharedApplication");
        const auto tile = send(app, "dockTile");
        const auto label = send(tile, "badgeLabel");
        const auto bytes = label ? reinterpret_cast<const char *(*)(id, SEL)>(objc_msgSend)(label, sel_registerName("UTF8String")) : nullptr;
        check(QString::fromUtf8(bytes) == (total ? QString::number(total) : QString()), "native Table-triggered Dock aggregate");
    }
#endif
    qInfo() << "PASS TX053 project sidebar/Dock aggregate" << primaryCount << otherCount << total;
}
