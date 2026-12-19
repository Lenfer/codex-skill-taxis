#pragma once

#include "workspace_table_read_aggregate.hpp"

void testWorkspaceTableRead(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots, bool restart)
{
    check(QTest::qWaitForWindowExposed(window), "table read window");
    if (QGuiApplication::platformName() != "offscreen") {
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window), "native table read window inactive");
    }
    auto *scene = window->contentItem();
    bindDockBadge(*qGuiApp, workspace);
    auto *button = needItem(scene, "tableMarkAllAsRead");
    auto *boardButton = needItem(scene, "markAllAsRead");
    auto *board = needItem(scene, "boardButton");
    auto *table = needItem(scene, "tableButton");
    auto *due = needItem(scene, "dueFilter");
    auto *rows = needItem(scene, "tableRows");
    auto *scroll = needItem(scene, "tableScroll");
    auto *search = needItem(scene, "search");
    const auto other = QUrl::fromLocalFile(root.absoluteFilePath("../other"));
    const auto primary = QUrl::fromLocalFile(root.absolutePath());
    const auto edit = [&](const QString &id, const QByteArray &from, const QByteArray &to) {
        const auto path = workspace.current() + "/ergasis/" + id + ".yaml";
        auto source = contents(path);
        check(source.contains(from), "table read edit fixture");
        replace(path, source.replace(from, to));
    };
    const auto count = [&](const QString &id) { return workspace.taskChanges(id).size(); };
    const auto capture = [&](const QString &name) {
        QTest::qWait(180);
        check(window->grabWindow().save(shots.filePath("table-read-" + name + ".png")), "table read screenshot");
    };
    const auto filter = [&](int value) {
        window->setProperty("dueFilter", value);
        QTest::qWait(100);
    };
    const auto clickRead = [&] {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, button->mapToScene(button->boundingRect().center()).toPoint());
        QTest::qWait(160);
    };
    const auto checkCleared = [&] {
        check(!button->isEnabled() && !boardButton->isEnabled() && count("RD-001") == 0
              && count("RD-030") == 0 && count("RD-040") == 0 && count("RD-004") == 1,
              "active read scope or completed events incorrect");
    };
    window->resize(1360, 850);
    press(table);
    if (restart) {
        check(button->isEnabled() && count("RD-001") == 1 && count("RD-030") == 0
              && count("RD-040") == 0 && count("RD-004") == 1,
              "checkpoint restart resurrected cleared events or lost new/completed events");
        check(needItem(scene, "tableChangesNumber-RD-001")->property("text") == "1", "restart Table count");
        press(board);
        check(needItem(scene, "events-RD-001")->property("text") == "1", "restart Board count");
        check(workspace.openProject(other) && count("RD-001") == 1, "other project lost event across restart");
        qInfo("PASS TX053 checkpoint restart, subsequent event, completed and other-project isolation");
        return;
    }
    check(button->isVisible() && !button->isEnabled(), "initial Table action");
    check(workspace.openProject(other), "open other project");
    edit("RD-001", "Initial", "Other");
    workspace.refresh();
    filter(2);
    check(rows->property("count") == 0 && button->isEnabled(), "empty Due result hid project-level action");
    checkTableReadAggregate(scene, workspace, 0, 1);
    capture("empty-due-enabled");
    clickRead();
    check(!button->isEnabled() && count("RD-001") == 0, "empty Due read failed");
    checkTableReadAggregate(scene, workspace, 0, 0);
    edit("RD-001", "Other", "Other later");
    workspace.refresh();
    check(count("RD-001") == 1 && workspace.openProject(primary), "other project event fixture");
    filter(0);
    for (const QString &id : {QString("RD-001"), QString("RD-004"), QString("RD-030")})
        edit(id, "Initial", "Updated");
    check(QTest::qWaitFor([&] { return count("RD-001") == 1 && count("RD-004") == 1
              && count("RD-030") == 1; }, 5000), "external Table read events missing");
    check(button->isEnabled() && boardButton->isEnabled(), "Board and Table availability differ");
    check(needItem(scene, "tableChangesNumber-RD-001")->property("text") == "1"
          && needItem(scene, "tableChangesNumber-RD-004")->property("text") == "1", "initial Table active/completed counts");
    checkTableReadAggregate(scene, workspace, 2, 1);
    capture("all-unread");
    filter(2);
    check(rows->property("count") == 5 && button->isEnabled()
          && needItem(scene, "tableChanges-RD-040")->property("count") == 0,
          "Due filter excluded unread scope");
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    check(accessible && accessible->text(QAccessible::Name) == "Mark all as read"
          && accessible->text(QAccessible::Description) == "Applies to all active tasks in this project, including tasks hidden by the Due filter.",
          "Table action accessible name or scope");
    for (int width : {1360, 1024, 810}) {
        window->resize(width, width == 810 ? 550 : 850);
        QTest::qWait(120);
        const QPointF position(width - 260, 46);
        check(button->mapToScene(QPointF()) == position && button->size() == QSizeF(116, 28)
              && due->mapToScene(QPointF()) == QPointF(width - 384, 46)
              && needItem(scene, "tableOpenTasks")->mapToScene(QPointF()) == QPointF(width - 136, 46),
              "Table action header geometry");
        capture(QString("enabled-%1").arg(width));
        act(window, "showTask", "RD-040");
        check(!button->isEnabled() && !due->isEnabled() && button->mapToScene(QPointF()) == position, "modal altered Table action");
        auto *card = needItem(scene, "card-RD-040");
        const auto cardFocus = [&] {
            for (auto *focus = window->activeFocusItem(); focus; focus = focus->parentItem())
                if (focus == card) return true;
            return false;
        };
        check(cardFocus(), "Table modal did not receive focus");
        for (int i = 0; i < 8; ++i) {
            QTest::keyClick(window, Qt::Key_Tab);
            check(cardFocus(), "Tab escaped Table modal");
        }
        for (int i = 0; i < 8; ++i) {
            QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
            check(cardFocus(), "Shift-Tab escaped Table modal");
        }
        capture(QString("modal-%1").arg(width));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
        QTest::qWait(160);
        check(window->property("shownId").toString().isEmpty() && button->isEnabled() && count("RD-001") == 1,
              "modal backdrop read events or did not dismiss");
    }
    search->setProperty("text", "  absent  ");
    QTest::qWait(100);
    check(!button->isVisible() && !boardButton->isVisible() && rows->property("count") == 0
          && due->mapToScene(QPointF()) == QPointF(550, 46), "search did not hide Mark correctly");
    capture("search-hidden");
    search->setProperty("text", "  ");
    QTest::qWait(100);
    check(button->isVisible() && button->isEnabled(), "whitespace search hid action");
    search->setProperty("text", "");
    act(window, "showTask", "RD-040");
    act(window, "pin", "RD-040");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(160);
    check(needItem(scene, "tableOpenTasks")->isEnabled(), "pinned Open tasks keyboard target missing");
    // First clear while every visible No due cell contains zero; later clear while scrolled with hidden undated events.
    due->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Tab);
    check(button->hasActiveFocus(), "Tab skipped enabled Table read action");
    QTest::qWait(500);
    capture("scope-focus");
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(120);
    checkCleared();
    checkTableReadAggregate(scene, workspace, 0, 1);
    check(due->hasActiveFocus(), "keyboard focus did not return to Due after successful read");
    QTest::keyClick(window, Qt::Key_Tab);
    check(needItem(scene, "tableOpenTasks")->hasActiveFocus(), "Tab reached disabled Table read action");
    capture("cleared");
    filter(0);
    check(!needItem(scene, "tableChanges-RD-001")->isVisible()
          && needItem(scene, "tableChangesNumber-RD-004")->property("text") == "1", "read Table active/completed counts");
    capture("all-cleared");
    for (const QString &id : {QString("RD-001"), QString("RD-030"), QString("RD-040")})
        edit(id, id == "RD-040" ? "Initial" : "Updated", "Later");
    check(QTest::qWaitFor([&] { return count("RD-001") == 1 && count("RD-030") == 1
              && count("RD-040") == 1; }, 5000), "new active events after read missing");
    checkTableReadAggregate(scene, workspace, 3, 1);
    filter(1);
    rows->setProperty("currentIndex", 24);
    rows->setProperty("contentY", 1000);
    QTest::qWait(180);
    const auto y = rows->property("contentY");
    const auto x = scroll->property("contentX");
    const auto index = rows->property("currentIndex");
    const auto selected = window->property("tableRows").value<QJSValue>().toVariant().toList().at(index.toInt()).toMap().value("id");
    const auto events = workspace.taskChanges("RD-001");
    const auto file = root.filePath("ergasis/RD-001.yaml");
    const auto history = contents(file);
    const auto stable = [&] {
        return rows->property("currentIndex") == index && qAbs(rows->property("contentY").toDouble() - y.toDouble()) < 1
            && scroll->property("contentX") == x && window->property("dueFilter") == 1
            && window->property("viewIndex") == 1 && workspace.current() == root.absolutePath()
            && window->property("tableRows").value<QJSValue>().toVariant().toList().at(index.toInt()).toMap().value("id") == selected;
    };
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("ergasis.yaml"));
    button->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("../settings"));
    QTest::qWait(120);
    check(button->isEnabled() && button->hasActiveFocus() && workspace.taskChanges("RD-001") == events
          && count("RD-030") == 1 && count("RD-040") == 1 && workspace.message().contains("Try again") && stable(),
          "failed read did not roll back or preserve focus/view");
    clickRead();
    checkCleared();
    checkTableReadAggregate(scene, workspace, 0, 1);
    check(stable() && contents(file) == history && workspace.message().isEmpty(), "retry modified selection/view/history or retained error");
    edit("RD-001", "Later", "After read");
    check(QTest::qWaitFor([&] { return count("RD-001") == 1; }, 5000)
          && workspace.taskChanges("RD-001") != events && button->isEnabled() && stable(), "new event identity or viewport after read");
    press(board);
    check(boardButton->isEnabled() && needItem(scene, "events-RD-001")->property("text") == "1", "Board parity after Table read");
    check(workspace.openProject(other) && count("RD-001") == 1 && workspace.openProject(primary), "read affected other project");
    qInfo("PASS TX053 actual Table and Board scope, empty and hidden Due, search, focus, modality, read rollback and retry, stable viewport, project isolation and new event");
}
