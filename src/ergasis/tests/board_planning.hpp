#pragma once
#include <QtMath>
namespace {
QPoint centerOf(QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width()/2, item->height()/2)).toPoint();
}

void beginPlanning(QQuickWindow *window, QQuickItem *tile, QPoint destination)
{
    const QPoint start = centerOf(tile);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(window, start + QPoint(24, 0), 80);
    QTest::mouseMove(window, destination, 80);
    QTest::qWait(100);
}

void testBoardPlanning(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    auto *scene = window->contentItem();
    window->resize(1440, 900);
    check(QTest::qWaitForWindowExposed(window), "planning window exposed");
    QTest::qWait(500);
    const auto status = [&](const QString &id) {
        const auto fresh = Project::load(root.absolutePath());
        return fresh.find(id)->status;
    };
    const auto tile = [&](const QString &id) { return needItem(scene, "boardTask-" + id); };
    const auto target = [&] {
        auto *lane = needItem(scene, "boardLane-planned");
        return lane->mapToScene(QPointF(lane->width()/2,lane->height()/2)).toPoint();
    };
    const auto preview = [&] { return needItem(scene, "boardDragPreview")->isVisible(); };
    const auto verify = [&](const QString &id) {
        const auto fresh = Project::load(root.absolutePath());
        const auto *task = fresh.find(id);
        check(task && task->status == "planned", "task not planned");
        const auto history = task->data["meta"]["history"];
        check(history.size() == 1 && value(history[0]["action"]) == "status_changed"
              && value(history[0]["actor"]) == "Владелец", "planning history incorrect");
        check(!task->data["assignment"].IsDefined() && !task->data["git"].IsDefined(),
              "planning launched task");
        check(workspace.taskChanges(id).isEmpty(), "local commit marked unread");
    };
    const auto snapshot = [&] {
        QMap<QString, QByteArray> bytes;
        for (const auto &name : QDir(root.filePath("ergasis")).entryList({"*.yaml"}, QDir::Files)) {
            QFile file(root.filePath("ergasis/" + name));
            check(file.open(QIODevice::ReadOnly), "read planning fixture");
            bytes[name] = file.readAll();
        }
        return bytes;
    };
    const QStringList ids{"PD-001", "PD-007", "PD-004", "PD-006", "PD-005"};
    const QStringList statuses{"backlog", "planned", "in_progress", "blocked", "in_review"};
    const auto originalFiles = snapshot();
    for (int from = 0; from < ids.size(); ++from) {
        for (int to = 0; to < statuses.size(); ++to) {
            if (from == 0 && to == 1)
                continue;
            qInfo() << "invalid planning" << ids[from] << statuses[to];
            const auto destination = centerOf(needItem(scene, "boardLane-" + statuses[to]));
            beginPlanning(window, tile(ids[from]), destination);
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
            QTest::qWait(230);
            check(!preview() && snapshot() == originalFiles, "forbidden lane pair wrote data");
            check(window->property("drawerId").toString().isEmpty(), "forbidden gesture opened a task");
        }
    }

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centerOf(tile("PD-001")));
    QTest::qWait(250);
    check(window->property("drawerId").toString() == "PD-001" && snapshot() == originalFiles,
          "ordinary click did not open source without planning");
    act(window, "closeCard", QString("PD-001"));
    QTest::qWait(250);
    auto *first = tile("PD-001");
    const QPoint original = centerOf(first);
    const QPoint invalid = centerOf(needItem(scene, "boardLane-in_progress"));
    beginPlanning(window, first, invalid);
    check(preview(), "drag preview not shown");
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, invalid);
    QTest::qWait(300);
    check(status("PD-001") == "backlog" && !preview(), "invalid target changed task");
    beginPlanning(window, tile("PD-001"), target());
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target());
    QTest::qWait(300);
    check(status("PD-001") == "backlog" && !preview(), "Esc committed planning");
    check(centerOf(tile("PD-001")) == original, "cancellation moved source");

    beginPlanning(window, tile("PD-001"), target());
    check(preview(), "valid drag preview missing");
    auto *drag = needItem(scene, "boardPlanningDrag");
    auto *outline = needItem(scene, "plannedDropOutline");
    const int left = qCeil(outline->mapToScene(QPointF()).x());
    const int right = qCeil(outline->mapToScene(QPointF(outline->width(), 0)).x());
    const QPoint middle = centerOf(outline);
    const int top = qCeil(outline->mapToScene(QPointF(0, -20)).y());
    const int bottom = qCeil(outline->mapToScene(QPointF(0, outline->height())).y());
    for (const auto &point : {QPoint(left-1, middle.y()), QPoint(left, middle.y()),
                              QPoint(right-1, middle.y()), QPoint(right, middle.y()),
                              QPoint(middle.x(), top-1), QPoint(middle.x(), top),
                              QPoint(middle.x(), bottom-1), QPoint(middle.x(), bottom)}) {
        QTest::mouseMove(window, point, 80);
        QTest::qWait(70);
        check(drag->property("eligible").toBool() == (point.x() >= left && point.x() < right &&
              point.y() >= top && point.y() < bottom), "Planned hit boundary");
    }
    QTest::mouseMove(window, target(), 80);
    check(window->grabWindow().save(shots.filePath("planning-full.png")), "planning full capture");
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target());
    QTest::qWait(450);
    verify("PD-001");
    // D050 leaves the board intact and disables it while a card is shown.
    act(window, "showTask", QString("PD-002"));
    QTest::qWait(250);
    check(!tile("PD-002")->isEnabled() && window->property("modalDrawer").toBool(),
          "modal must disable drag source");
    const auto beforeModal = snapshot();
    const auto outside = QPoint(50, 200);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, outside);
    QTest::mouseMove(window, outside + QPoint(0, 30), 100);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, outside + QPoint(0, 30));
    check(window->property("shownId") == "PD-002" && !preview() &&
          snapshot() == beforeModal, "overlay gesture changed data or dismissed card");
    act(window, "closeCard", QString("PD-002"));
    for (const auto [width, id] : {std::pair{1360, QString("PD-002")},
                                  std::pair{1024, QString("PD-003")}}) {
        window->resize(width, 850);
        QTest::qWait(350);
        auto *source = tile(id);
        const QPoint destination = target();
        beginPlanning(window, source, destination);
        check(preview(), "closed shell drag preview missing");
        check(window->grabWindow().save(shots.filePath(QString("planning-closed-%1.png").arg(width))), "closed shell capture");
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
        QTest::qWait(500);
        verify(id);
    }
    // External changes accumulated earlier must survive a local planning commit.
    const auto pendingSource = root.filePath("ergasis/PD-008.yaml");
    const auto pendingSibling = root.filePath("ergasis/PD-004.yaml");
    const auto append = [&](const QString &path, const QByteArray &suffix) {
        QFile file(path);
        check(file.open(QIODevice::Append), "append external change");
        check(file.write(suffix) == suffix.size(), "write external change");
    };
    append(pendingSource, "description: Existing external source change\n");
    append(pendingSibling, "description: Existing external sibling change\n");
    workspace.refresh();
    const auto sourceEvents = workspace.taskChanges("PD-008");
    const auto siblingEvents = workspace.taskChanges("PD-004");
    check(!sourceEvents.isEmpty() && !siblingEvents.isEmpty(), "fixtures have no external events");
    auto fresh = Project::load(root.absolutePath());
    auto *pending = fresh.find("PD-008");
    QLockFile locked(pendingSource + ".lock");
    check(locked.tryLock(), "set planning write fault");
    check(!workspace.planBacklog(workspace.current(), pending->id, QString::fromLatin1(pending->revision)),
          "write lock accepted");
    check(status("PD-008") == "backlog" && workspace.planningMessage().contains("Could not plan"),
          "failed write did not preserve task or report reason");
    locked.unlock();
    append(pendingSibling, "due: 2026-12-31\n");
    check(workspace.planBacklog(workspace.current(), pending->id, QString::fromLatin1(pending->revision)),
          "external sibling update prevented local plan");
    check(workspace.taskChanges("PD-008") == sourceEvents, "local drop changed source unread events");
    const auto afterward = workspace.taskChanges("PD-004");
    check(afterward.size() > siblingEvents.size(), "sibling update was lost");
    for (const auto &event : siblingEvents)
        check(afterward.contains(event), "previous sibling event disappeared");
    append(pendingSource, "due: 2026-12-30\n");
    workspace.refresh();
    check(workspace.taskChanges("PD-008").size() > sourceEvents.size(), "later external source update was lost");
    const auto stableEvents = workspace.taskChanges("PD-008");
    workspace.refresh();
    check(stableEvents == workspace.taskChanges("PD-008"), "external event duplicated");
    {
        Workspace reopened(true);
        check(reopened.openProject(QUrl::fromLocalFile(root.absolutePath())), "reopen planning board");
        check(reopened.taskChanges("PD-008") == stableEvents &&
              reopened.taskChanges("PD-004") == afterward, "persisted unread baseline lost");
        check(reopened.taskChanges("PD-001").isEmpty(), "local planning event returned after reopening");
    }
    fresh = Project::load(root.absolutePath());
    const auto *blocked = fresh.find("PD-006");
    check(!workspace.planBacklog(workspace.current(), blocked->id, QString::fromLatin1(blocked->revision)),
          "blocked underlying backlog accepted");
    check(status("PD-006") == "backlog", "blocked YAML changed");
    const auto *other = fresh.find("PD-004");
    check(!workspace.planBacklog(workspace.current(), other->id, "stale"), "stale revision accepted");
    check(!workspace.planBacklog("/invalid-project", other->id, QString::fromLatin1(other->revision)),
          "wrong project accepted");
    qInfo("PASS board planning gestures and atomic backend");
}
}
