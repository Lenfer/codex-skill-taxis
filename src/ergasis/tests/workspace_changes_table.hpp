#pragma once

// TX-052: real model events, passive badges, geometry and unchanged row navigation.
void testWorkspaceChangesTable(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    check(QTest::qWaitForWindowExposed(window), "table window not exposed");
    if (QGuiApplication::platformName() != "offscreen") {
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window), "native table window inactive");
    }
    auto *scene = window->contentItem();
    auto *board = needItem(scene, "boardButton");
    auto *table = needItem(scene, "tableButton");
    auto *rows = needItem(scene, "tableRows");
    auto *scroll = needItem(scene, "tableScroll");
    const auto badge = [&](const QString &id) { return needItem(scene, "tableChanges-" + id); };
    const auto number = [&](const QString &id) { return needItem(scene, "tableChangesNumber-" + id); };
    const auto capture = [&](const QString &name) {
        check(window->grabWindow().save(shots.filePath(name + ".png")), "Changes screenshot failed");
    };
    const auto verifyCount = [&](const QString &id, int count) {
        check(workspace.taskChanges(id).size() == count && badge(id)->property("count").toInt() == count,
              "model and Table Changes count differ");
        check(badge(id)->isVisible() == (count > 0)
              && number(id)->property("text").toString() == (count ? QString::number(count) : QString()),
              "Table zero or numeric cell incorrect");
        if (count) {
            const auto font = number(id)->property("font").value<QFont>();
            check(number(id)->width() + 6 <= badge(id)->width() && badge(id)->height() == 18
                  && (count >= 10 || badge(id)->width() == 18)
                  && QFontInfo(font).family() == "JetBrains Mono" && font.pixelSize() == 11
                  && badge(id)->property("color").value<QColor>() == QColor("#ff6363"), "numeric capsule styling");
        }
    };
    const auto edit = [&](const QString &id, const QByteArray &from, const QByteArray &to) {
        const auto path = root.filePath("ergasis/" + id + ".yaml");
        auto data = contents(path);
        check(data.contains(from), "invalid edit fixture");
        replace(path, data.replace(from, to));
    };
    window->resize(1360, 850);
    press(table);
    verifyCount("CH-001", 0);
    verifyCount("CH-002", 0);
    edit("CH-001", "Initial", "Updated");
    edit("CH-002", "Initial", "Updated");
    edit("CH-004", "Initial", "Updated");
    const auto second = root.filePath("ergasis/CH-002.yaml");
    replace(second, contents(second) + "description: New detail\ncomments: [{body: New comment}]\n");
    check(QTest::qWaitFor([&] { return workspace.taskChanges("CH-002").size() == 3; }, 5000),
          "external events not detected");
    verifyCount("CH-001", 1);
    verifyCount("CH-002", 3);
    verifyCount("CH-003", 0);
    verifyCount("CH-004", 1);
    press(board);
    for (const auto &id : {QString("CH-001"), QString("CH-002")})
        check(needItem(scene, "events-" + id)->property("text").toInt() == workspace.taskChanges(id).size(),
              "Board and Table value mismatch");
    press(table);
    const auto clickCell = [&](const QString &id) {
        auto *cell = badge(id)->parentItem();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cell->mapToScene(cell->boundingRect().center()).toPoint());
        QTest::qWait(160);
        check(window->property("shownId") == id, "Changes cell did not open ordinary task");
    };
    for (const auto &id : {QString("CH-001"), QString("CH-003")}) {
        const auto before = workspace.taskChanges(id).size();
        clickCell(id);
        check(workspace.taskChanges(id).size() == before, "ordinary row click marked events read");
        act(window, "closeCard", id);
    }
    auto *row = needItem(scene, "tableTask-CH-002");
    auto *accessible = QAccessible::queryAccessibleInterface(row);
    check(accessible && accessible->text(QAccessible::Name).contains("long caption")
          && accessible->text(QAccessible::Description).contains("3 unread changes"), "row accessibility");
    row->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(160);
    check(window->property("shownId") == "CH-002", "row keyboard activation");
    act(window, "closeCard", "CH-002");
    // Real individual disclosure clears one task while other task counts survive.
    press(board);
    press(needItem(scene, "events-CH-001"));
    QTest::qWait(200);
    check(workspace.taskChanges("CH-001").isEmpty(), "Board disclosure did not mark task read");
    act(window, "closeCard", "CH-001");
    press(table);
    verifyCount("CH-001", 0);
    verifyCount("CH-002", 3);
    verifyCount("CH-004", 1);
    edit("CH-001", "Updated", "New event");
    check(QTest::qWaitFor([&] { return badge("CH-001")->property("count").toInt() == 1; }, 5000), "new event missing after read");
    press(board);
    check(needItem(scene, "events-CH-001")->property("text") == "1", "Board new event parity");
    press(table);
    const QList<QList<int>> sizes = {{1360, 1080, 100, 468, 112, 216, 184},
                                    {1024, 788, 100, 300, 96, 158, 134},
                                    {810, 574, 82, 199, 80, 115, 98}};
    for (const auto &size : sizes) {
        window->resize(size[0], size[0] == 810 ? 550 : 850);
        QTest::qWait(160);
        auto *header = needItem(scene, "tableChangesHeader");
        auto *caption = needItem(scene, "tableCaption-CH-002");
        auto *cell = badge("CH-002")->parentItem();
        qInfo() << "columns" << size << "scroll" << scroll->width() << "caption" << caption->width()
                << "header" << header->width() << header->mapToScene(QPointF()) << "cell" << cell->width() << cell->mapToScene(QPointF())
                << "badge center" << badge("CH-002")->mapToScene(badge("CH-002")->boundingRect().center())
                << "header center" << header->mapToScene(header->boundingRect().center());
        check(scroll->width() == size[1] && header->width() == size[4] && caption->width() == size[3]
              && header->mapToScene(QPointF()).x() == scroll->mapToScene(QPointF()).x() + size[2] + size[3]
              && header->mapToScene(QPointF()).x() == cell->mapToScene(QPointF()).x()
              && cell->width() == size[4] && needItem(scene, "sortDue")->width() == size[6]
              && qAbs(badge("CH-002")->mapToScene(badge("CH-002")->boundingRect().center()).x()
                  - header->mapToScene(header->boundingRect().center()).x()) <= 0.5, "column geometry or alignment");
        verifyCount("CH-001", 1);
        verifyCount("CH-002", 3);
        capture(QString("table-changes-%1").arg(size[0]));
        // Bounded synthetic stress of the same native capsule, followed by a real model refresh.
        badge("CH-002")->setProperty("count", 99999);
        QTest::qWait(60);
        check(number("CH-002")->property("text") == "99 999" && number("CH-002")->width() + 6 <= badge("CH-002")->width()
              && badge("CH-002")->width() <= cell->width(), "99 999 synthetic count clipped");
        capture(QString("table-changes-stress-%1").arg(size[0]));
        badge("CH-002")->setProperty("count", 3);
        QTest::qWait(60);
        const auto headerPosition = header->mapToScene(QPointF());
        const auto scrollSize = scroll->size();
        clickCell("CH-002");
        check(!header->isEnabled() && header->mapToScene(QPointF()) == headerPosition && scroll->size() == scrollSize,
              "modal altered Changes underlay");
        capture(QString("table-changes-modal-%1").arg(size[0]));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
        QTest::qWait(160);
        check(window->property("shownId").toString().isEmpty() && header->isEnabled(), "modal backdrop did not close");
    }
    auto *search = needItem(scene, "search");
    search->setProperty("text", "Updated");
    window->setProperty("dueFilter", 1);
    QTest::qWait(120);
    verifyCount("CH-004", 1);
    press(needItem(scene, "sortDue"));
    check(badge("CH-004")->parentItem()->mapToScene(QPointF()).x() == needItem(scene, "tableChangesHeader")->mapToScene(QPointF()).x(),
          "sort changed Changes alignment");
    press(needItem(scene, "sortDue"));
    search->setProperty("text", "");
    QTest::qWait(130);
    rows->setProperty("currentIndex", 15);
    rows->setProperty("contentY", 500);
    QTest::qWait(120);
    const double y = rows->property("contentY").toDouble();
    edit("CH-016", "Initial", "External");
    check(QTest::qWaitFor([&] { return workspace.taskChanges("CH-016").size() == 1; }, 5000), "scrolled event not detected");
    qInfo() << "pre/post refresh view" << y << rows->property("contentY") << rows->property("currentIndex");
    verifyCount("CH-016", 1);
    check(rows->property("currentIndex") == 15 && qAbs(rows->property("contentY").toDouble() - y) < 1
          && window->property("dueFilter") == 1, "external event moved viewport or selection");
    clickCell("CH-016");
    press(needItem(scene, "showChanges"));
    check(workspace.taskChanges("CH-016").isEmpty(), "card disclosure did not read events");
    act(window, "closeCard", "CH-016");
    verifyCount("CH-016", 0);
    check(rows->property("currentIndex") == 15 && qAbs(rows->property("contentY").toDouble() - y) < 1,
          "individual read moved viewport or selection");
    qInfo("PASS TX052 real 0/1/3 and completed counts, Board parity, passive row click/keyboard, external read/new events, viewport, sort, search and three D050 sizes; 99999 synthetic badge stress");
}
