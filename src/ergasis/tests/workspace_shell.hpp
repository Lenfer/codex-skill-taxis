#pragma once

// Exercise the accepted TX-059 shell independently of later header/Changes work.
void testWorkspaceShell(QQuickWindow *window, const QDir &shots)
{
    check(QTest::qWaitForWindowExposed(window), "workspace shell not exposed");
    if (QGuiApplication::platformName() != "offscreen") {
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window), "native workspace window inactive");
    }
    auto *scene = window->contentItem();
    window->resize(1360, 850);
    QTest::qWait(180);
    auto *board = needItem(scene, "boardButton");
    auto *table = needItem(scene, "tableButton");
    check(board->width() == 108 && board->height() == 32 && table->width() == 108
          && board->mapToScene(QPointF()) == QPointF(262, 0)
          && table->mapToScene(QPointF()) == QPointF(374, 0)
          && !item(scene, "timelineButton"), "workspace tabs diverged from accepted bounds");
    auto *search = needItem(scene, "search");
    check(search->mapToScene(QPointF()) == QPointF(14, 64), "sidebar search position");
    board->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::qWait(60);
    check(table->hasActiveFocus(), "tab focus did not reach Table");
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(100);
    check(window->property("viewIndex").toInt() == 1, "keyboard Table activation");
    const auto ids = [&] {
        auto rows = window->property("tableRows").value<QJSValue>().toVariant().toList();
        QStringList result;
        for (const auto &row : rows) result << row.toMap().value("id").toString();
        return result;
    };
    check(ids() == QStringList({"WS-001", "WS-002", "WS-003", "WS-004"}), "Due asc, stable equal and no date");
    press(needItem(scene, "sortDue"));
    check(ids() == QStringList({"WS-003", "WS-001", "WS-002", "WS-004"}), "Due desc, stable equal and no date");
    window->setProperty("dueFilter", 2);
    QTest::qWait(100);
    check(ids() == QStringList({"WS-004"}), "No due filter");
    window->setProperty("dueFilter", 1);
    search->setProperty("text", "completed");
    QTest::qWait(100);
    check(ids() == QStringList({"WS-002"}) && window->property("activeCount").toInt() == 3, "completed search + Due and active count");
    search->setProperty("text", "");
    window->setProperty("dueFilter", 0);
    QTest::qWait(100);
    check(ids().size() == 4, "clear filter must preserve completed rows");
    act(window, "showTask", "WS-001");
    auto *pinned = needItem(scene, "card-WS-001");
    act(window, "pin", "WS-001");
    check(window->property("pinnedCount").toInt() == 1 && pinned->isVisible(), "pin current card");
    needItem(pinned, "commentEditor")->setProperty("text", "pinned draft");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(150);
    check(!pinned->isVisible() && window->property("pinnedCount").toInt() == 1, "background Hide did not retain pin");
    auto *openTasks = needItem(scene, "tableOpenTasks");
    press(openTasks);
    auto *entry = needItem(scene, "openPinned-WS-001");
    entry->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(100);
    check(pinned->isVisible() && window->property("activeId").toString() == "WS-001", "keyboard Open tasks restore pin");
    const auto *pinnedDraft = needItem(pinned, "commentEditor")->property("textDocument").value<QQuickTextDocument *>();
    check(pinnedDraft && pinnedDraft->textDocument()->toPlainText() == "pinned draft", "background Hide discarded pinned draft");
    needItem(pinned, "commentEditor")->setProperty("text", "");
    act(window, "showTask", "WS-003");
    auto *ordinary = needItem(scene, "card-WS-003");
    check(!ordinary->property("pinned").toBool() && !pinned->isVisible(), "ordinary became implicitly pinned");
    needItem(ordinary, "commentEditor")->setProperty("text", "private draft");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(130);
    check(window->property("drawerId").toString() == "WS-003" && window->property("confirmTitle") == "Close task", "backdrop bypassed unsent guard");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(100);
    auto *draftDocument = needItem(ordinary, "commentEditor")->property("textDocument").value<QQuickTextDocument *>();
    check(ordinary->isVisible() && draftDocument && draftDocument->textDocument()->toPlainText() == "private draft", "cancelled replacement lost draft");
    needItem(ordinary, "commentEditor")->setProperty("text", "");
    act(window, "showTask", "WS-004");
    check(!item(scene, "card-WS-003") && window->property("pinnedCount").toInt() == 1, "ordinary replacement retained old handle");
    auto *surface = needItem(scene, "surface");
    auto *current = needItem(scene, "card-WS-004");
    auto *tableScroll = needItem(scene, "tableScroll");
    const auto filter = window->property("dueFilter");
    for (const auto [width, drawerWidth] : {std::pair{1360, 666}, std::pair{1024, 820}, std::pair{810, 606}}) {
        const int height = width == 810 ? 550 : 850;
        window->resize(width, height);
        QTest::qWait(150);
        check(current->mapToScene(QPointF()) == QPointF(width - drawerWidth, 0)
              && current->width() == drawerWidth && current->height() == scene->height(), "D050 drawer geometry");
        check(!needItem(scene, "sidebar")->isEnabled() && !surface->isEnabled() && !board->isEnabled()
              && !table->isEnabled() && tableScroll->width() >= width - (width >= 1200 ? 248 : 204) - 32,
              "modal overlay allowed covered controls or resized Table");
        check(window->property("dueFilter") == filter && ids().size() == 4, "overlay changed Table context");
        check(window->grabWindow().save(shots.filePath(QString("workspace-%1-overlay.png").arg(width))), "overlay screenshot");
        auto *expand = needItem(current, "expandTask");
        press(expand);
        check(current->x() == (width >= 1200 ? 248 : 0) && current->height() == scene->height()
              && !surface->isEnabled(), "expanded modal geometry or accessibility");
        press(expand);
        check(current->width() == drawerWidth, "collapse failed to restore normal width");
    }
    // Higher popups consume their own first Escape/outside click, never the card dismissal.
    auto *dateButton = needItem(current, "dueDateButton");
    auto *datePopup = current->findChild<QObject *>("datePopup");
    check(datePopup, "missing nested date popup");
    press(dateButton);
    check(datePopup->property("visible").toBool(), "date popup not opened");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(160);
    check(!datePopup->property("visible").toBool() && window->property("shownId") == "WS-004", "Escape dismissed nested and card together");
    press(dateButton);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(160);
    check(!datePopup->property("visible").toBool() && window->property("shownId") == "WS-004", "outside click dismissed nested and card together");
    const auto contentWidth = tableScroll->width();
    const auto contentX = tableScroll->property("contentX");
    const auto direction = window->property("dueAscending");
    const auto mode = window->property("viewIndex");
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, QPoint(100, 82));
    QTest::qWait(100);
    check(item(scene, "card-WS-004") && window->property("shownId") == "WS-004", "right click dismissed panel");
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 82));
    QTest::mouseMove(window, QPoint(100, 160), 20);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 160));
    QTest::qWait(100);
    check(item(scene, "card-WS-004") && window->property("shownId") == "WS-004", "drag on backdrop dismissed panel");
    if (QGuiApplication::platformName() != "offscreen") {
#ifdef Q_OS_MACOS
        const auto application = reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(
            reinterpret_cast<id>(objc_getClass("NSApplication")), sel_registerName("sharedApplication"));
        reinterpret_cast<void (*)(id, SEL, BOOL)>(objc_msgSend)(application, sel_registerName("activateIgnoringOtherApps:"), YES);
#endif
        window->raise();
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window, 3000), "native overlay window inactive");
    }
    QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier);
    QTest::qWait(180);
#ifdef Q_OS_MACOS
    if (!window->property("shownId").toString().isEmpty() && QGuiApplication::platformName() == "cocoa") {
        qInfo() << "Native synthetic Ctrl-K did not resolve; try Meta mapping";
        QTest::keyClick(window, Qt::Key_K, Qt::MetaModifier);
        QTest::qWait(180);
    }
#endif
    qInfo() << "Search shortcut state" << window->isActive() << window->property("shownId") << search->hasActiveFocus();
    check(!item(scene, "card-WS-004") && search->hasActiveFocus(), "shortcut did not close ordinary overlay and focus search");
    check(tableScroll->width() == contentWidth && tableScroll->property("contentX") == contentX
          && window->property("viewIndex") == mode && window->property("dueAscending") == direction,
          "overlay close changed Table viewport, mode or Due");
    // A click at the covered Board tab only dismisses the ordinary drawer, never activates the tab.
    window->resize(1360, 850);
    QTest::qWait(150);
    act(window, "showTask", "WS-004");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(300, 16));
    QTest::qWait(150);
    check(!item(scene, "card-WS-004") && window->property("viewIndex").toInt() == 1, "backdrop click through to Board tab");
    press(openTasks);
    entry = needItem(scene, "openPinned-WS-001");
    entry->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Delete);
    QTest::qWait(120);
    check(!item(scene, "card-WS-001") && window->property("pinnedCount").toInt() == 0, "keyboard close did not release pin");
    press(board);
    auto *columns = needItem(scene, "boardColumns");
    for (const int width : {1360, 1024, 810}) {
        window->resize(width, width == 810 ? 550 : 850);
        QTest::qWait(140);
        const auto capacity = columns->property("contentWidth").toReal() - columns->width();
        columns->setProperty("contentX", qMax(0., capacity));
        QTest::qWait(80);
        const auto horizontal = columns->property("contentX");
        const auto widthBefore = columns->width();
        QPointer<QQuickItem> lane = needItem(scene, "boardLane-backlog");
        const auto vertical = lane->property("contentY");
        QPointer<QQuickItem> tile = needItem(lane, "boardTask-WS-001");
        const auto tileSize = tile->size();
        act(window, "showTask", "WS-001");
        auto *card = needItem(scene, "card-WS-001");
        check(lane && tile && columns->width() == widthBefore && columns->property("contentX") == horizontal
              && lane->property("contentY") == vertical && tile->size() == tileSize,
              "opening modal rebuilt/scrolled/resized underlying Board");
        const auto belongsToCard = [&] {
            for (auto *focus = window->activeFocusItem(); focus; focus = focus->parentItem())
                if (focus == card) return true;
            return false;
        };
        for (int i = 0; i < 12; ++i) {
            QTest::keyClick(window, Qt::Key_Tab);
            check(belongsToCard(), "Tab escaped modal to underlay");
        }
        for (int i = 0; i < 12; ++i) {
            QTest::keyClick(window, Qt::Key_Backtab, Qt::ShiftModifier);
            check(belongsToCard(), "Shift-Tab escaped modal to underlay");
        }
        QWheelEvent wheel(QPointF(100, 250), QPointF(window->mapToGlobal(QPoint(100, 250))), QPoint(),
                          QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTest::qWait(100);
        check(columns->property("contentX") == horizontal && lane->property("contentY") == vertical,
              "wheel passed from backdrop to Board");
        check(window->grabWindow().save(shots.filePath(QString("workspace-%1-board-overlay.png").arg(width))), "Board overlay capture");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(100, 250));
        QTest::qWait(120);
        check(!item(scene, "card-WS-001") && lane && tile && columns->width() == widthBefore
              && columns->property("contentX") == horizontal && lane->property("contentY") == vertical && tile->size() == tileSize,
              "dismiss rebuilt/scrolled/resized underlying Board");
    }
    qInfo("PASS TX050 workspace tabs, Due ordering and filters, explicit pins, discard guard, all-size modal and focus, Board viewport, Tab trap and wheel");
}
