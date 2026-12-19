#pragma once
namespace {
void testPlanningHorizontal(QQuickWindow *window)
{
    auto *scene = window->contentItem();
    window->resize(810, 550);
    check(QTest::qWaitForWindowExposed(window), "horizontal planning window exposed");
    QTest::qWait(400);
    auto *board = needItem(scene, "board");
    auto *viewport = board->property("planningViewport").value<QQuickItem *>();
    check(viewport, "horizontal planning viewport");
    const qreal maximum = viewport->property("contentWidth").toReal() - viewport->width();
    check(maximum > 0, "horizontal planning fixture must scroll");
    auto *source = needItem(scene, "boardTask-PD-001");
    auto *planned = needItem(scene, "boardLane-planned");
    beginPlanning(window, source, centerOf(planned));
    auto *drag = needItem(scene, "boardPlanningDrag");
    check(drag->property("eligible").toBool(), "initial Planned hotspot not eligible");
    QTest::mouseMove(window, centerOf(source), 80);
    QTest::qWait(90);
    check(drag->property("sourceHovered").toBool(), "visible source hotspot not recognized");
    check(viewport->setProperty("contentX", maximum), "move horizontal viewport");
    QTest::qWait(150);
    check(!drag->property("sourceHovered").toBool(), "stationary hotspot tracked clipped source");
    const QPoint clipped = centerOf(planned);
    QTest::mouseMove(window, clipped, 80);
    QTest::qWait(100);
    check(!drag->property("eligible").toBool(), "clipped Planned accepts invisible hotspot");
    check(viewport->setProperty("contentX", maximum / 2), "partially scroll Planned");
    QTest::qWait(100);
    const QPoint visible = centerOf(planned);
    QTest::mouseMove(window, visible, 80);
    QTest::qWait(100);
    check(drag->property("eligible").toBool(), "visible part of Planned rejected");
    check(viewport->setProperty("contentX", 0), "return horizontal viewport");
    QTest::qWait(100);
    const QPoint restored = centerOf(planned);
    QTest::mouseMove(window, restored, 80);
    QTest::qWait(100);
    check(drag->property("eligible").toBool(), "Planned did not become eligible after return");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, restored);
    QTest::qWait(150);
    check(!drag->property("dragging").toBool(), "horizontal drag did not cancel");
    qInfo("PASS horizontal clipped Planned and restored hit target");
}
void testBoardPlanningEmpty(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    auto *scene = window->contentItem();
    window->resize(810, 550);
    check(QTest::qWaitForWindowExposed(window), "minimum planning window exposed");
    QTest::qWait(450);
    act(window, "showTask", QString("EP-001"));
    QTest::qWait(350);
    auto *draft = needItem(needItem(scene, "card-EP-001"), "commentEditor");
    check(draft->setProperty("text", "Keep this unsent comment"), "populate unsent comment");
    const auto originalDraft = draft->property("text").toString();
    act(window, "pin", QString("EP-001"));
    check(window->property("pinnedCount").toInt() == 1, "pin draft");
    act(window, "hideCard", QString("EP-001"));
    check(!window->property("modalDrawer").toBool(), "Hide did not expose unchanged board");
    check(originalDraft.contains("Keep this unsent comment"), "unsent draft fixture not populated");
    auto *backlog = needItem(scene, "boardLane-backlog");
    const auto anchor = firstVisible(backlog);
    const auto tile = [&] { return needItem(scene, "boardTask-EP-001"); };
    auto *planned = needItem(scene, "boardLane-planned");
    check(planned->isVisible(), "empty real Planned missing from closed board");
    const auto begin = [&] {
        beginPlanning(window, tile(), centerOf(tile()) + QPoint(35, 0));
        check(planned->isVisible(), "empty real Planned not visible");
        const auto destination = centerOf(planned);
        QTest::mouseMove(window, destination, 100);
        QTest::qWait(100);
        check(needItem(scene, "boardPlanningDrag")->property("eligible").toBool(),
              "empty Planned unavailable");
        return destination;
    };
    const auto escape = begin();
    check(window->grabWindow().save(shots.filePath("planning-minimum-empty.png")),
          "empty minimum capture");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, escape);
    QTest::qWait(250);
    assertAnchor(backlog, anchor);
    check(draft->property("text").toString() == originalDraft, "cancel lost draft");
    const auto staleDestination = begin();
    const auto sourceFile = root.filePath("ergasis/EP-001.yaml");
    const auto original = contents(sourceFile);
    auto remote = original;
    remote.replace("status: backlog", "status: in_progress");
    replace(sourceFile, remote);
    workspace.refresh();
    QTest::qWait(250);
    check(!needItem(scene, "boardPlanningDrag")->property("dragging").toBool(),
          "destroyed source left a ghost drag");
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, staleDestination);
    QTest::qWait(150);
    check(contents(sourceFile) == remote, "release after source destruction overwrote external status");
    replace(sourceFile, original);
    workspace.refresh();
    QTest::qWait(250);
    window->requestActivate();
    check(QTest::qWaitForWindowActive(window), "planning focus fixture not active");
    const auto destination = begin();
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
    QTest::qWait(450);
    const auto fresh = Project::load(root.absolutePath());
    const auto *saved = fresh.find("EP-001");
    check(saved && saved->status == "planned" && saved->data["meta"]["history"].size() == 1,
          "last Backlog planning was not atomic");
    check(window->property("pinnedCount").toInt() == 1 &&
              draft->property("text").toString() == originalDraft, "last Backlog lost hidden pinned draft");
    check(planned->isVisible() && backlog->isVisible() && backlog->property("count").toInt() == 0,
          "closed Board lane geometry changed after drop");
    qInfo() << "final focus" << (window->activeFocusItem() ? window->activeFocusItem()->objectName() : QString()) << "window active" << window->isActive();
    check(window->isActive(), "planning focus fixture deactivated");
    check(window->activeFocusItem() == needItem(scene, "boardHeading"), "missing heading focus fallback");
    act(window, "selectTab", QString("EP-001"));
    check(window->property("activeId") == "EP-001" && draft->property("text").toString() == originalDraft,
          "returning pinned draft after planning");
    qInfo("PASS minimum empty Planned, last Backlog, preserved hidden pinned draft and focus");
}

void testBoardPlanningScroll(QQuickWindow *window, Workspace &, const QDir &root, const QDir &shots)
{
    auto *scene = window->contentItem();
    window->resize(1360, 850);
    check(QTest::qWaitForWindowExposed(window), "planning scroll exposed");
    QTest::qWait(500);
    auto *backlog = scrollLane(scene, "backlog");
    auto *planned = scrollLane(scene, "planned");
    prepareLane(backlog, 860);
    prepareLane(planned, 1410);
    const auto sourceAnchor = firstVisible(backlog);
    const auto targetAnchor = firstVisible(planned);
    auto *source = needItem(backlog, "boardTask-" + sourceAnchor.id);
    const QPoint destination = centerOf(planned);
    beginPlanning(window, source, destination);
    check(needItem(scene, "boardPlanningDrag")->property("eligible").toBool(), "scrolled Planned not eligible");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
    QTest::qWait(300);
    assertAnchor(backlog, sourceAnchor);
    assertAnchor(planned, targetAnchor);
    beginPlanning(window, source, destination);
    check(window->grabWindow().save(shots.filePath("planning-scrolled.png")), "scrolled drag capture");
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
    QTest::qWait(400);
    check(Project::load(root.absolutePath()).find(sourceAnchor.id)->status == "planned",
          "scrolled drag did not plan source");
    assertAnchor(planned, targetAnchor);
    const QString next = QString("SC-%1").arg(sourceAnchor.id.mid(3).toInt() + 1, 3, 10, QLatin1Char('0'));
    assertAnchor(backlog, {next, sourceAnchor.offset});
    qInfo("PASS scrolled drag cancellation and target anchor after success");
}
}
