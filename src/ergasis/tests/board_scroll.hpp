#pragma once
#include <QWheelEvent>
namespace {
struct LaneAnchor {
    QString id;
    qreal offset;
};
LaneAnchor firstVisibleAt(QQuickItem *lane, qreal top)
{
    const auto content = lane->property("contentItem").value<QQuickItem *>();
    QQuickItem *first = nullptr;
    for (auto *child : content->childItems()) {
        if (!child->objectName().startsWith("boardTask-") || child->height() <= 0
                || child->y() + child->height() <= top || child->y() >= top + lane->height())
            continue;
        if (!first || child->y() < first->y())
            first = child;
    }
    check(first, "no visible anchor tile");
    return {first->objectName().mid(10), first->y() - top};
}
LaneAnchor firstVisible(QQuickItem *lane)
{
    return firstVisibleAt(lane, lane->property("contentY").toReal());
}
void assertAnchor(QQuickItem *lane, const LaneAnchor &expected)
{
    const auto actual = firstVisible(lane);
    qInfo().nospace() << lane->objectName() << " expected " << expected.id << ' ' << expected.offset
        << " actual " << actual.id << ' ' << actual.offset;
    auto *tile = needItem(lane, "boardTask-" + expected.id);
    const qreal clamped = qMax(expected.offset, -qMax(qreal(0), tile->height() - 1));
    const auto origin = lane->property("originY").toReal();
    const auto maximum = origin + qMax(qreal(0), lane->property("contentHeight").toReal() - lane->height());
    const auto wanted = qBound(origin, tile->y() - clamped, maximum);
    const auto bounded = firstVisibleAt(lane, wanted);
    check(actual.id == bounded.id && qAbs(actual.offset - bounded.offset) <= 2, "board anchor changed");
}
QQuickItem *scrollLane(QQuickItem *scene, const QString &status)
{
    return needItem(scene, "boardLane-" + status);
}
void prepareLane(QQuickItem *lane, qreal position)
{
    check(lane->setProperty("contentY", position), "set lane offset");
    QTest::qWait(180);
    check(firstVisible(lane).offset < 5, "invalid prepared anchor");
}
void wheelLane(QQuickWindow *window, QQuickItem *lane)
{
    const auto position = lane->mapToScene(QPointF(lane->width() / 2, lane->height() / 2));
    QWheelEvent wheel(position, window->mapToGlobal(position.toPoint()), QPoint(), QPoint(0, -360),
        Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(window, &wheel);
    QTest::qWait(700);
}
void dragScrollbar(QQuickWindow *window, QQuickItem *lane)
{
    auto *bar = needItem(lane, lane->objectName() + "-scrollbar");
    auto *thumb = bar->property("contentItem").value<QQuickItem *>();
    const QPoint start = thumb->mapToScene(QPointF(thumb->width()/2, thumb->height()/2)).toPoint();
    const QPoint end = start + QPoint(0, 30);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(window, end, 150);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
    QTest::qWait(350);
}

#include "board_scroll_edges.hpp"
void testBoardScroll(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    auto *scene = window->contentItem();
    window->resize(1360, 850);
    check(QTest::qWaitForWindowExposed(window), "scroll board window");
    QTest::qWait(500);
    auto *backlog = scrollLane(scene, "backlog");
    auto *planned = scrollLane(scene, "planned");
    auto *progress = scrollLane(scene, "in_progress");
    prepareLane(backlog, 860);
    prepareLane(planned, 1410);
    prepareLane(progress, 1920);
    auto savedBacklog = firstVisible(backlog);
    auto savedPlanned = firstVisible(planned);
    auto savedProgress = firstVisible(progress);
    check(window->grabWindow().save(shots.filePath("scroll-full.png")), "full scroll capture");
    // D050 modal does not resize, hide, or reposition the underlay; wheel
    // input is swallowed until the panel is closed.
    const auto boardWidth = backlog->width();
    const auto boardHeight = backlog->height();
    act(window, "showTask", savedBacklog.id);
    QTest::qWait(250);
    assertAnchor(backlog, savedBacklog);
    assertAnchor(planned, savedPlanned);
    assertAnchor(progress, savedProgress);
    check(progress->isVisible() && !progress->isEnabled()
          && backlog->width() == boardWidth && backlog->height() == boardHeight,
          "modal changed underlay geometry");
    check(window->grabWindow().save(shots.filePath("scroll-modal.png")), "modal scroll capture");
    wheelLane(window, backlog);
    assertAnchor(backlog, savedBacklog);
    act(window, "closeCard", savedBacklog.id);
    assertAnchor(backlog, savedBacklog);
    const auto beforeWheel = firstVisible(backlog);
    wheelLane(window, backlog);
    savedBacklog = firstVisible(backlog);
    check(savedBacklog.id != beforeWheel.id || qAbs(savedBacklog.offset - beforeWheel.offset) > 2, "wheel did not scroll");
    assertAnchor(planned, savedPlanned);
    assertAnchor(progress, savedProgress);
    const auto beforeDrag = firstVisible(planned);
    dragScrollbar(window, planned);
    savedPlanned = firstVisible(planned);
    check(savedPlanned.id != beforeDrag.id || qAbs(savedPlanned.offset - beforeDrag.offset) > 2, "scrollbar did not scroll");
    act(window, "showTask", savedPlanned.id);
    QTest::qWait(200);
    assertAnchor(planned, savedPlanned);
    act(window, "closeCard", savedPlanned.id);
    QTest::qWait(250);
    assertAnchor(backlog, savedBacklog);
    assertAnchor(planned, savedPlanned);
    assertAnchor(progress, savedProgress);
    savedBacklog = firstVisible(backlog);
    savedPlanned = firstVisible(planned);
    window->resize(1024, 850);
    QTest::qWait(200);
    assertAnchor(backlog, savedBacklog);
    assertAnchor(planned, savedPlanned);
    act(window, "showTask", savedPlanned.id);
    QTest::qWait(200);
    assertAnchor(planned, savedPlanned);
    window->resize(810, 550);
    QTest::qWait(200);
    assertAnchor(planned, savedPlanned);
    act(window, "closeCard", savedPlanned.id);
    QTest::qWait(200);
    assertAnchor(backlog, savedBacklog);
    assertAnchor(planned, savedPlanned);
    check(window->grabWindow().save(shots.filePath("scroll-return.png")), "return scroll capture");
    savedBacklog = firstVisible(backlog);
    savedPlanned = firstVisible(planned);
    // On the same narrow retained board, the first wheel after modal Close must work.
    const auto narrowBefore = firstVisible(backlog);
    wheelLane(window, backlog);
    savedBacklog = firstVisible(backlog);
    check(savedBacklog.id != narrowBefore.id || qAbs(savedBacklog.offset - narrowBefore.offset) > 2,
          "narrow wheel after modal Close did not scroll");
    assertAnchor(planned, savedPlanned);
    const auto point = backlog->mapToScene(QPointF(backlog->width()/2, backlog->height()/2));
    QWheelEvent pixelWheel(point, window->mapToGlobal(point.toPoint()), QPoint(0, -120), QPoint(),
                           Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(window, &pixelWheel);
    QTest::qWait(250);
    const auto afterPixel = firstVisible(backlog);
    check(afterPixel.id != savedBacklog.id || qAbs(afterPixel.offset - savedBacklog.offset) > 2,
          "narrow pixel wheel did not scroll");
    savedBacklog = afterPixel;
    auto *horizontal = needItem(scene, "boardColumns");
    const auto oldX = horizontal->property("contentX").toDouble();
    QWheelEvent horizontalWheel(point, window->mapToGlobal(point.toPoint()), QPoint(), QPoint(-360, 0),
                               Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(window, &horizontalWheel);
    QTest::qWait(700);
    check(horizontal->property("contentX").toDouble() > oldX, "horizontal wheel lost in nested lane");
    assertAnchor(backlog, savedBacklog);
    horizontal->setProperty("contentX", oldX);
    QTest::qWait(100);
    act(window, "selectView", 1);
    act(window, "selectView", 0);
    QTest::qWait(250);
    backlog = scrollLane(scene, "backlog");
    planned = scrollLane(scene, "planned");
    assertAnchor(backlog, savedBacklog);
    assertAnchor(planned, savedPlanned);
    // Send manual input synchronously while the lane's restore is pending.
    check(QMetaObject::invokeMethod(backlog, "requestRestore"), "schedule pending restore");
    check(backlog->property("restoring").toBool(), "restore must be pending before user input");
    wheelLane(window, backlog);
    const auto afterInput = firstVisible(backlog);
    check(!backlog->property("restoring").toBool(), "restore pending after wheel input");
    check(afterInput.id != savedBacklog.id || qAbs(afterInput.offset - savedBacklog.offset) > 2,
          "manual input lost to pending restore");
    QTest::qWait(300);
    assertAnchor(backlog, afterInput);
    const auto file = root.filePath("ergasis/" + afterInput.id + ".yaml");
    const auto previousData = contents(file);
    auto updatedData = previousData;
    updatedData.replace("caption:", "caption: Additional text in a much longer title ");
    replace(file, updatedData);
    workspace.refresh();
    QTest::qWait(250);
    assertAnchor(backlog, afterInput);
    auto movedData = updatedData;
    movedData.replace("status: backlog", "status: planned");
    replace(file, movedData);
    workspace.refresh();
    QTest::qWait(250);
    const auto successor = QString("SC-%1").arg(afterInput.id.mid(3).toInt() + 1, 3, 10, QChar('0'));
    assertAnchor(backlog, {successor, afterInput.offset});
    assertAnchor(planned, savedPlanned);
    // Prepare the end of the lane, then increase viewport height to force bottom clamping.
    check(QMetaObject::invokeMethod(backlog, "positionViewAtEnd"), "position lane at end");
    QTest::qWait(250);
    window->resize(810, 850);
    QTest::qWait(350);
    const auto end = backlog->property("originY").toReal()
        + qMax(qreal(0), backlog->property("contentHeight").toReal() - backlog->height());
    check(qAbs(backlog->property("contentY").toReal() - end) <= 2, "bottom clamp did not reach end");
    const auto bottomAnchor = firstVisibleAt(backlog, end);
    assertAnchor(backlog, bottomAnchor);
    auto *search = needItem(scene, "search");
    search->setProperty("text", "Task SC-001");
    QTest::qWait(200);
    search->setProperty("text", "");
    QTest::qWait(250);
    assertAnchor(backlog, bottomAnchor);
    act(window, "openProject", QUrl::fromLocalFile(root.filePath("other")));
    QTest::qWait(250);
    check(firstVisible(backlog).id == "SC-001", "new project inherited previous scroll");
    act(window, "openProject", QUrl::fromLocalFile(root.absolutePath()));
    QTest::qWait(250);
    assertAnchor(backlog, bottomAnchor);
    check(window->grabWindow().save(shots.filePath("scroll-bottom.png")), "bottom scroll capture");
    testImmediateScrollAndEmptyLanes(window, workspace, root);
    qInfo("PASS board scroll independent columns, wheel, drawer and hidden lanes");
}
}
