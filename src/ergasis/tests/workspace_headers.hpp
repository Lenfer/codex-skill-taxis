#pragma once

// TX-051: compare both production views against identical live workspace data.
void testWorkspaceHeaders(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    check(QTest::qWaitForWindowExposed(window), "headers window not exposed");
    if (QGuiApplication::platformName() != "offscreen") {
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window), "native headers window inactive");
    }
    auto *scene = window->contentItem();
    auto *board = needItem(scene, "boardButton");
    auto *table = needItem(scene, "tableButton");
    auto *search = needItem(scene, "search");
    const auto countText = [&](const QString &view) {
        return needItem(scene, view + "SummaryCount")->property("text").toString();
    };
    const auto checkCounts = [&](const QString &boardText, const QString &tableText) {
        check(countText("board") == boardText && countText("table") == tableText,
              "Board/Table header count differs from the expected live model");
    };
    const auto verifyHeader = [&](const QString &view, const QString &title, int width) {
        auto *heading = needItem(scene, view + "Heading");
        auto *count = needItem(scene, view + "SummaryCount");
        auto *line = needItem(scene, view + "HeaderDivider");
        auto *open = needItem(scene, view + "OpenTasks");
        const int left = width >= 1200 ? 264 : 220;
        check(heading->isVisible() && heading->property("text") == title,
              "view heading is absent or incorrect");
        const auto headingFont = heading->property("font").value<QFont>();
        const auto countFont = count->property("font").value<QFont>();
        check(QFontInfo(headingFont).family() == "JetBrains Mono" && headingFont.pixelSize() == 20
              && QFontInfo(countFont).family() == "Golos Text" && countFont.pixelSize() == 12,
              "header typography drifted");
        check(qAbs(heading->mapToScene(QPointF()).x() - left) < 1
              && qAbs(count->mapToScene(QPointF()).x() - heading->mapToScene(QPointF()).x() - heading->width() - 9) < 1
              && line->mapToScene(QPointF()) == QPointF(left, 88) && line->height() == 1
              && line->width() == width - left - 16
              && open->mapToScene(QPointF()) == QPointF(width - 136, 46)
              && count->mapToScene(QPointF()).x() + count->width() < open->mapToScene(QPointF()).x(),
              "header bounds, shared margin or alignment drifted");
        auto *lastAction = needItem(scene, view == "board" ? "markAllAsRead" : "tableMarkAllAsRead");
        if (lastAction->isVisible())
            check(lastAction->mapToScene(QPointF()) == QPointF(width - 260, 46), "last action misaligned");
        if (view == "table") {
            check(needItem(scene, "dueFilter")->mapToScene(QPointF()) == QPointF(width - (lastAction->isVisible() ? 384 : 260), 46),
                  "Due filter alignment drifted");
            check(needItem(scene, "tableScroll")->mapToScene(QPointF()).y() == 101,
                  "table column headings not 12 px after the shared divider");
        }
    };
    const int initialCount = window->property("activeCount").toInt();
    const bool stress = initialCount == 9999;
    check(initialCount == 7 || stress, "unexpected headers fixture");
    const QString initial = QString("%1 active").arg(initialCount);
    for (const int width : {1360, 1024, 810}) {
        window->resize(width, width == 810 ? 550 : 850);
        QTest::qWait(150);
        const auto save = [&](const QString &view) {
            check(window->grabWindow().save(shots.filePath(QString("%1-header-%2.png").arg(view).arg(width))), "header screenshot");
        };
        press(board);
        checkCounts(initial, initial);
        verifyHeader("board", "Board", width);
        save("board");
        press(table);
        verifyHeader("table", "Table", width);
        save("table");
        if (stress) continue;
        auto *heading = needItem(scene, "tableHeading");
        auto *line = needItem(scene, "tableHeaderDivider");
        auto *scroll = needItem(scene, "tableScroll");
        const QPointF headingBefore = heading->mapToScene(QPointF());
        const QPointF lineBefore = line->mapToScene(QPointF());
        const QSizeF viewportBefore = scroll->size();
        act(window, "showTask", "HS-001");
        check(!heading->isEnabled() && !needItem(scene, "dueFilter")->isEnabled()
              && heading->mapToScene(QPointF()) == headingBefore && line->mapToScene(QPointF()) == lineBefore
              && scroll->size() == viewportBefore, "D050 changed or enabled underlay header");
        save("table-modal");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
        QTest::qWait(150);
        check(window->property("shownId").toString().isEmpty() && heading->isEnabled()
              && heading->mapToScene(QPointF()) == headingBefore && scroll->size() == viewportBefore,
              "modal close changed header/viewport");
    }
    if (stress) {
        qInfo("PASS TX051 9999 active stress count and header geometry at 1360/1024/810");
        return;
    }
    window->setProperty("dueFilter", 2);
    QTest::qWait(100);
    checkCounts("7 active", "7 active");
    check(window->property("tableRows").value<QJSValue>().toVariant().toList().size() == 2,
          "Due filter did not restrict rows independently of active count");
    search->setProperty("text", "  match  ");
    QTest::qWait(100);
    checkCounts("Results: 3", "Results: 1");
    verifyHeader("table", "Search", 810);
    window->setProperty("dueFilter", 1);
    QTest::qWait(100);
    checkCounts("Results: 3", "Results: 2");
    check(window->property("tableRows").value<QJSValue>().toVariant().toList().size() == 2,
          "query plus Due dropped completed match");
    press(board);
    verifyHeader("board", "Search", 810);
    search->setProperty("text", "absent");
    QTest::qWait(100);
    checkCounts("Results: 0", "Results: 0");
    search->setProperty("text", "");
    window->setProperty("dueFilter", 0);
    QTest::qWait(100);
    checkCounts("7 active", "7 active");
    act(window, "showTask", "HS-001");
    act(window, "pin", "HS-001");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(150);
    press(table);
    auto *due = needItem(scene, "dueFilter");
    auto *open = needItem(scene, "tableOpenTasks");
    due->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Tab);
    check(open->hasActiveFocus(), "Tab did not reach Open tasks from Due");
    QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
    check(due->hasActiveFocus(), "Shift-Tab did not return to Due");
    act(window, "closeCard", "HS-001");
    // External edits: six active cards are completed, then the final one; both views update.
    const QStringList statuses = {"backlog", "planned", "in_progress", "blocked", "in_review", "planned"};
    for (int i = 1; i <= 6; ++i) {
        const QString path = root.filePath(QString("ergasis/HS-%1.yaml").arg(i, 3, 10, QChar('0')));
        auto source = contents(path);
        replace(path, source.replace(("status: " + statuses[i - 1]).toUtf8(), "status: completed"));
    }
    check(QTest::qWaitFor([&] { return countText("board") == "1 active" && countText("table") == "1 active"; }, 5000),
          "external completion did not refresh both summaries");
    const auto last = root.filePath("ergasis/HS-007.yaml");
    replace(last, contents(last).replace("status: backlog", "status: completed"));
    check(QTest::qWaitFor([&] { return countText("board") == "0 active" && countText("table") == "0 active"; }, 5000),
          "last completion did not refresh both summaries");
    check(window->property("tableRows").value<QJSValue>().toVariant().toList().size() == 8,
          "Table dropped completed rows when active count reached zero");
    replace(last, contents(last).replace("status: completed", "status: backlog"));
    check(QTest::qWaitFor([&] { return countText("board") == "1 active" && countText("table") == "1 active"; }, 5000),
          "reopened task did not refresh both summaries");
    QTemporaryDir empty;
    check(empty.isValid(), "empty fixture directory");
    replace(empty.filePath("ergasis.yaml"), "schema_version: 1\nproject: {name: Empty, prefix: EM}\nnext_number: 1\ntasks: {}\n");
    act(window, "openProject", QUrl::fromLocalFile(empty.path()));
    check(workspace.tasks().isEmpty(), "empty project switch failed");
    press(board);
    checkCounts("0 active", "0 active");
    verifyHeader("board", "Board", 810);
    check(window->grabWindow().save(shots.filePath("board-header-empty.png")), "empty Board screenshot");
    press(table);
    verifyHeader("table", "Table", 810);
    check(!needItem(scene, "tableOpenTasks")->isEnabled(), "empty Open tasks enabled");
    check(window->grabWindow().save(shots.filePath("table-header-empty.png")), "empty Table screenshot");
    act(window, "openProject", QUrl::fromLocalFile(root.absolutePath()));
    checkCounts("1 active", "1 active");
    replace(root.filePath("ergasis/HS-009.yaml"), "id: HS-009\ncaption: Newly created\nstatus: backlog\n");
    const auto index = root.filePath("ergasis.yaml");
    replace(index, contents(index).replace("next_number: 9", "next_number: 10") + "  HS-009: ergasis/HS-009.yaml\n");
    check(QTest::qWaitFor([&] { return countText("board") == "2 active" && countText("table") == "2 active"; }, 5000),
          "new task did not refresh both summaries");
    qInfo("PASS TX051 shared active counts 7/1/0/2, completed and query+Due, external update and new task, matching header sizes and D050 underlay, keyboard focus");
}
