// Included by board_scroll.hpp alongside its lane and anchor helpers.
void moveFixtureRange(const QDir &root, int first, int last, const QByteArray &from, const QByteArray &to)
{
    for (int i = first; i <= last; ++i) {
        const auto path = root.filePath(QString("ergasis/SC-%1.yaml").arg(i, 3, 10, QChar('0')));
        auto data = contents(path);
        data.replace("status: " + from, "status: " + to);
        replace(path, data);
    }
}

void testImmediateScrollAndEmptyLanes(QQuickWindow *window, Workspace &workspace, const QDir &root)
{
    window->resize(810, 850);
    check(QTest::qWaitForWindowExposed(window), "edge test board window");
    QTest::qWait(250);
    auto *scene = window->contentItem();
    auto *backlog = scrollLane(scene, "backlog");
    auto *progress = scrollLane(scene, "in_progress");
    prepareLane(progress, 900);
    prepareLane(backlog, 1500);
    const auto previous = firstVisible(backlog);
    check(previous.id != "SC-001", "prepare an old anchor before immediate manual move");
    // Run the same synchronous path as keyboard focus navigation, then open a card before callLater.
    check(QMetaObject::invokeMethod(backlog, "beginManualScroll"), "begin immediate manual move");
    check(QMetaObject::invokeMethod(backlog, "positionViewAtBeginning"), "move immediately to beginning");
    check(QMetaObject::invokeMethod(window, "showTask", Q_ARG(QVariant, QString("SC-001"))), "open before deferred snapshot");
    QTest::qWait(300);
    assertAnchor(backlog, {"SC-001", 0});
    check(progress->isVisible() && !progress->isEnabled(), "modal must keep progress geometry while disabled");
    moveFixtureRange(root, 81, 120, "in_progress", "planned");
    workspace.refresh();
    QTest::qWait(250);
    check(progress->property("count").toInt() == 0, "hidden lane is empty");
    moveFixtureRange(root, 161, 200, "in_review", "in_progress");
    workspace.refresh();
    QTest::qWait(250);
    act(window, "closeCard", "SC-001");
    QTest::qWait(250);
    assertAnchor(progress, {"SC-161", 0});
    prepareLane(progress, 1200);
    moveFixtureRange(root, 161, 200, "in_progress", "in_review");
    workspace.refresh();
    QTest::qWait(250);
    check(progress->property("count").toInt() == 0, "visible lane is empty");
    moveFixtureRange(root, 81, 120, "planned", "in_progress");
    workspace.refresh();
    QTest::qWait(250);
    assertAnchor(progress, {"SC-081", 0});
    qInfo("PASS immediate selection snapshots manual position; hidden and visible empty lanes reset");
}
