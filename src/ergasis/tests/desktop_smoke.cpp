#include "card.hpp"
#include "workspace.hpp"
#include "dock_badge.hpp"
#include <QAccessible>
#include <QCryptographicHash>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QLockFile>
#include <QPointer>
#include <QPainter>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTest>
#include <QWheelEvent>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextBlock>
#include <QTextImageFormat>
#include <algorithm>
#include <stdexcept>

#ifdef Q_OS_MACOS
#include <objc/message.h>
#include <objc/runtime.h>
#endif

namespace {
void check(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}
void act(QObject *root, const char *method, const QVariant &argument)
{
    check(QMetaObject::invokeMethod(root, method, Q_ARG(QVariant, argument)), method);
    QTest::qWait(130);
}
QQuickItem *item(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    for (auto *child : root->childItems())
        if (auto *match = item(child, name))
            return match;
    return nullptr;
}
QQuickItem *needItem(QQuickItem *root, const QString &name)
{
    auto *found = item(root, name);
    check(found, qPrintable("missing item " + name));
    return found;
}
void press(QQuickItem *control)
{
    check(QMetaObject::invokeMethod(control, "clicked"), "click failed");
    QTest::qWait(160);
}

void captureTaskProperties(QQuickWindow *window, const QDir &shots)
{
    window->resize(1360, 850);
    check(QTest::qWaitForWindowExposed(window), "Ergasis window was not exposed");
    act(window, "showTask", QString("PX-001"));
    auto *scene = window->contentItem();
    press(needItem(scene, "editMetadata"));
    check(needItem(scene, "metadataType-feature")->property("selected").toBool()
        && needItem(scene, "removeMetadataTag-0")->property("text").toString() == "Onboarding  ×"
        && needItem(scene, "removeMetadataTag-1")->property("text").toString() == "UI  ×"
        && !item(scene, "removeMetadataTag-2")
        && needItem(scene, "doneMetadata")->isEnabled(), "Penpot fixture did not render its saved properties");
    const auto *priority = needItem(scene, "metadataPriority");
    check(priority->property("text").toString() == "High", "wrong priority in the Penpot fixture");
    const auto verifyFont = [](const QQuickItem *label, int size, QFont::Weight weight) {
        check(label, "missing label in task properties");
        const auto font = label->property("font").value<QFont>();
        check(QFontInfo(font).family() == "Golos Text" && font.pixelSize() == size
            && font.weight() == weight, "unexpected font in task properties");
    };
    verifyFont(needItem(scene, "metadataTitle"), 20, QFont::DemiBold);
    verifyFont(priority, 14, QFont::Normal);
    verifyFont(needItem(scene, "metadataTags"), 14, QFont::Normal);
    for (const auto *id : {"removeMetadataTag-0", "removeMetadataTag-1"}) {
        auto *label = needItem(scene, id)->property("contentItem").value<QQuickItem *>();
        verifyFont(label, 13, QFont::DemiBold);
        check(!label->property("truncated").toBool(), "task properties clipped a fixture tag");
    }
    verifyFont(needItem(scene, "metadataType-feature")->property("contentItem").value<QQuickItem *>(),
               13, QFont::DemiBold);
    verifyFont(needItem(scene, "doneMetadata")->property("contentItem").value<QQuickItem *>(),
               13, QFont::DemiBold);
    const auto *panel = needItem(scene, "metadataPanel");
    const auto topLeft = panel->mapToScene(QPointF(0, 0)).toPoint();
    const QRect bounds(topLeft, panel->size().toSize());
    check(bounds.size() == QSize(456, 369), "task properties diverged from the Penpot panel size");
    const auto frame = window->grabWindow();
    check(frame.size() == window->size() && frame.rect().contains(bounds), "pixel capture requires a 1x frame");
    check(frame.copy(bounds).save(shots.filePath("task-properties.png")), "pixel capture failed");
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "cannot open file");
    return file.readAll();
}
void replace(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size(), "cannot replace file");
}

QByteArray hash(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

#ifdef Q_OS_MACOS
bool captureNativeOpenPanel(const QDir &shots)
{
    const auto send = [](id target, const char *method) {
        return reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(target, sel_registerName(method));
    };
    const auto app = send(reinterpret_cast<id>(objc_getClass("NSApplication")), "sharedApplication");
    const auto windows = send(app, "windows");
    const auto count = reinterpret_cast<unsigned long (*)(id, SEL)>(objc_msgSend)(windows, sel_registerName("count"));
    const auto openPanel = objc_getClass("NSOpenPanel");
    for (unsigned long i = 0; i < count; ++i) {
        const auto window = reinterpret_cast<id (*)(id, SEL, unsigned long)>(objc_msgSend)(
            windows, sel_registerName("objectAtIndex:"), i);
        if (!reinterpret_cast<BOOL (*)(id, SEL, Class)>(objc_msgSend)(
                window, sel_registerName("isKindOfClass:"), openPanel)
            || !reinterpret_cast<BOOL (*)(id, SEL)>(objc_msgSend)(window, sel_registerName("isVisible")))
            continue;
        const auto parent = send(window, "sheetParent");
        const auto number = reinterpret_cast<long (*)(id, SEL)>(objc_msgSend)(
            parent ? parent : window, sel_registerName("windowNumber"));
        const auto screenshot = shots.filePath("macos-attachment-picker.png");
        if (QProcess::execute("/usr/sbin/screencapture", {"-x", "-l", QString::number(number), screenshot}) != 0)
            qWarning("Native NSOpenPanel verified. macOS did not allow capturing it.");
        return true;
    }
    return false;
}
#endif

// Keep the strings and logical bounds alongside the 1x PNG. Penpot can then
// use the exact labels from this build, including computed dates and hashes.
void collectReviewText(QQuickItem *item, QRectF clip, QJsonArray &labels)
{
    if (!item->isVisible() || item->opacity() <= 0)
        return;
    const auto bounds = item->mapRectToScene(item->boundingRect());
    if (item->clip())
        clip = clip.intersected(bounds);
    if (clip.isEmpty())
        return;
    if (bounds.intersects(clip) && item->property("contentWidth").isValid()) {
        const auto text = item->property("text").toString();
        const auto font = item->property("font").value<QFont>();
        if (!text.isEmpty() && font.pixelSize() > 0) {
            labels.append(QJsonObject{{"text", text}, {"x", bounds.x()}, {"y", bounds.y()},
                {"width", bounds.width()}, {"height", bounds.height()},
                {"family", QFontInfo(font).family()}, {"size", font.pixelSize()}, {"weight", int(font.weight())},
                {"color", item->property("color").value<QColor>().name()}});
        }
    }
    for (auto *child : item->childItems())
        collectReviewText(child, clip, labels);
}

// Change only text ink in the disposable preview. Hiding entire Text items
// would also hide their child icons and could cause a layout pass.
void captureBackground(QQuickWindow *window, const QImage &original, const QString &path)
{
    QList<std::pair<QPointer<QQuickItem>, QColor>> saved;
    const auto hideInk = [&](auto &&visit, QQuickItem *item) -> void {
        if (!item->isVisible())
            return;
        if (item->property("font").isValid() && item->property("contentWidth").isValid()
            && !item->property("text").toString().isEmpty() && item->property("color").isValid()) {
            saved.append({item, item->property("color").value<QColor>()});
            item->setProperty("color", QColor(Qt::transparent));
        }
        for (auto *child : item->childItems())
            visit(visit, child);
    };
    hideInk(hideInk, window->contentItem());
    QTest::qWait(80);
    const auto background = window->grabWindow();
    for (const auto &[item, color] : saved) {
        check(!item.isNull(), "review item destroyed during text isolation");
        item->setProperty("color", color);
    }
    QTest::qWait(80);
    check(!saved.isEmpty() && background != original && window->grabWindow() == original,
          "text isolation changed the native frame");
    check(background.save(path), "text-free control capture");
}

void captureDiffPreview(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots,
                        bool reviewPreview)
{
    const QString id = "СВ-24";
    const auto path = root.filePath("ergasis/" + id + ".yaml");
    const auto capture = [&](const QString &state, int width) {
        window->resize(width, 850);
        QTest::qWait(180);
        const auto frame = window->grabWindow();
        if (reviewPreview) {
            check(frame.size() == QSize(width, 850) && frame.devicePixelRatio() == 1,
                  "review capture requires a 1x frame");
            // Verify the painted cross separately from its larger hit target.
            const QPoint center(width - 38, 87);
            QRect ink;
            int peak = 0;
            for (int dy = -8; dy < 8; ++dy) {
                for (int dx = -8; dx < 8; ++dx) {
                    const auto point = center + QPoint(dx, dy);
                    const auto color = frame.pixelColor(point);
                    if (color != QColor(0x19, 0x19, 0x19)) {
                        ink |= QRect(point, QSize(1, 1));
                        peak = std::max(peak, color.red());
                    }
                }
            }
            check(ink == QRect(center - QPoint(5, 5), QSize(10, 10)) && peak == 0xb7,
                  "review close icon must be centered, 10x10 and muted");
            // Measure painted pixels, including the verification marks. The
            // containing buttons stay wider than the artwork for hit testing.
            const int left = width == 1024 ? 264 : 448;
            const int badge = width == 1024 ? 589 : 839;
            const auto checkIcon = [&](int x, int y, const QRect &expected, QRgb foreground) {
                QRect painted;
                bool hasForeground = false;
                for (int row = y - 2; row < y + 18; ++row) {
                    for (int col = x - 2; col < x + 16; ++col) {
                        const auto rgb = frame.pixel(col, row);
                        hasForeground |= rgb == foreground;
                        // Separate the red/green strokes from the dark badge and row.
                        if (std::abs(qRed(rgb) - qGreen(rgb)) > 30)
                            painted |= QRect(col, row, 1, 1);
                    }
                }
                check(hasForeground && painted == expected.translated(x, y),
                      "attachment icon color, position or size differs from Penpot");
            };
            checkIcon(left, 708, {2, 0, 12, 16}, qRgb(255, 99, 99));
            checkIcon(left, 769, {2, 0, 12, 16}, qRgb(89, 212, 153));
            checkIcon(badge, 710, {2, 3, 12, 9}, qRgb(89, 212, 153));
            checkIcon(badge + 37, 771, {2, 3, 12, 9}, qRgb(89, 212, 153));
            check(frame.save(shots.filePath(QString("qt-%1-%2.png").arg(state).arg(width))), "review capture");
            QJsonArray labels;
            collectReviewText(window->contentItem(), frame.rect(), labels);
            const auto *card = needItem(window->contentItem(), "card-" + id);
            const auto rounds = card->property("item").toMap().value("rounds").toList();
            const auto selection = card->property("disclosedChanges").toList();
            check(!rounds.isEmpty() && !selection.isEmpty(), "missing review round or selection");
            const auto current = rounds.first().toMap();
            const auto hunks = selection.last().toMap().value("hunks").toList();
            check(!hunks.isEmpty(), "missing selected Git diff");
            const auto last = hunks.last().toMap();
            const QJsonObject snapshot{{"task", id}, {"width", width}, {"height", frame.height()},
                {"version", current.value("version").toString()}, {"round", current.value("number").toString()},
                {"seen", int(selection.size())}, {"incoming", int(workspace.taskChanges(id).size())},
                {"lastHunk", QJsonObject::fromVariantMap(last)}, {"labels", labels}};
            const auto bytes = QJsonDocument(snapshot).toJson();
            QFile output(shots.filePath(QString("qt-%1-%2.json").arg(state).arg(width)));
            check(output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size(), "review data export");
            captureBackground(window, frame, shots.filePath(QString("background-%1.png").arg(width)));
            return;
        }
        check(!frame.isNull() && frame.scaled(width, 850, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
              .save(shots.filePath(QString("qt-%1-%2.png").arg(state).arg(width))), "diff capture");
    };
    const auto acknowledge = [&] {
        QStringList ids;
        for (const auto &event : workspace.taskChanges(id))
            ids.append(event.toMap().value("id").toString());
        workspace.markChangesRead(id, ids);
    };
    const auto update = [&](const QString &file) {
        replace(path, contents(root.filePath(file)));
        workspace.refresh();
        QTest::qWait(140);
    };
    if (reviewPreview) {
        check(QTest::qWaitForWindowExposed(window), "review window was not exposed");
        for (int i = 1; i <= 31; ++i) {
            replace(path, contents(root.filePath(QString("revision-%1.yaml").arg(i))));
            workspace.refresh();
        }
        update("removed.yaml");
        const auto events = workspace.taskChanges(id);
        check(events.size() == 125, "review fixture must have 125 changes");
        const auto hunks = events.last().toMap().value("hunks").toList();
        check(hunks.size() == 1 && hunks.first().toMap().value("removed").toInt() == 3,
              "expected the three-line deletion at the end");
        act(window, "showTask", id);
        auto *card = needItem(window->contentItem(), "card-" + id);
        press(needItem(card, "showReviewChanges"));
        press(needItem(card, "lastDiffBlock"));
        update("incoming.yaml");
        check(workspace.taskChanges(id).size() == 1 && card->property("changeBlock").toInt() == 124
              && card->property("disclosedChanges").toList().size() == 125,
              "incoming change disturbed the final diff block");
        const auto task = card->property("item").toMap();
        check(task.value("comments").toList().size() == 4 && task.value("attachments").toList().size() == 2
              && needItem(card, "approveReview")->isEnabled(), "review data differs from the reference");
        for (const int width : {1024, 1360}) {
            capture("stress-new", width);
            auto *close = needItem(card, "closeTask");
            const auto center = close->mapToScene(close->boundingRect().center());
            check(close->width() == 28 && close->height() == 30
                  && center == QPointF(width - 38, 87), "review close button geometry");
        }
        auto *leading = needItem(card, "toggleLeadingContext");
        press(leading);
        check(leading->property("text").toString() == "⌃"
              && needItem(card, "reviewDiffFeed")->height() == 356,
              "preceding lines could not be expanded in the existing diff panel");
        press(leading);
        press(needItem(card, "writeReviewComment"));
        check(card->property("section").toInt() == 0 && needItem(card, "commentEditor")->hasActiveFocus(),
              "write comment did not focus the editor");
        return;
    }
    act(window, "showTask", id);
    auto *card = needItem(window->contentItem(), "card-" + id);
    check(workspace.taskChanges(id).isEmpty(), "initial load reported changes");
    update("example-after.yaml");
    const auto normal = workspace.taskChanges(id);
    check(normal.size() == 3, "expected three external edits");
    const auto hunks = normal.first().toMap().value("hunks").toList();
    check(hunks.size() == 3, "expected three separate YAML diff blocks");
    const auto rows = hunks.first().toMap().value("rows").toList();
    check(std::any_of(rows.cbegin(), rows.cend(), [](const QVariant &row) {
        return row.toMap().value("oldLine") == 10008 && row.toMap().value("kind").toString() == "removed";
    }), "old YAML line number is incorrect");
    for (const int width : {1024, 1360})
        capture("changes-closed", width);
    press(needItem(card, "showReviewChanges"));
    check(workspace.taskChanges(id).isEmpty(), "disclosure did not acknowledge the captured events");
    for (const int width : {1024, 1360})
        capture("changes", width);
    auto *context = needItem(card, "toggleDiffContext");
    press(context);
    check(context->property("text").toString() == "Hide context", "context did not expand");
    capture("changes-context", 1024);
    act(window, "removeCard", id);
    update("stress-before.yaml");
    acknowledge();
    update("stress-first-block.yaml");
    update("stress-early-comments.yaml");
    update("stress-attachment.yaml");
    update("stress-late-comments.yaml");
    update("stress-after.yaml");
    const auto many = workspace.taskChanges(id);
    qsizetype blocks = 0;
    for (const auto &event : many)
        blocks += event.toMap().value("hunks").toList().size();
    check(many.size() == 125 && blocks == 125, "expected 125 independent updates and YAML blocks");
    act(window, "showTask", id);
    card = needItem(window->contentItem(), "card-" + id);
    press(needItem(card, "showReviewChanges"));
    check(workspace.taskChanges(id).isEmpty(), "stress disclosure did not acknowledge the captured events");
    for (const auto &[position, name] : {std::pair{0, "stress-first"}, {62, "stress-middle"}, {124, "stress-last"}}) {
        if (position == 124) {
            press(needItem(card, "lastDiffBlock"));
        } else if (position == 62) {
            auto *jump = needItem(card, "changeBlockNumber");
            jump->setProperty("text", "63");
            check(QMetaObject::invokeMethod(jump, "accepted"), "diff jump failed");
        }
        check(card->property("changeBlock").toInt() == position, "diff navigation landed on the wrong block");
        for (const int width : {1024, 1360})
            capture(name, width);
    }
    check(!needItem(card, "nextDiffBlock")->isEnabled(), "next is enabled at the final block");
    update("stress-new.yaml");
    check(workspace.taskChanges(id).size() == 1 && card->property("changeBlock").toInt() == 124
          && card->property("disclosedChanges").toList().size() == 125, "new change disturbed the disclosed selection");
    for (const int width : {1024, 1360}) {
        capture("stress-new", width);
        for (const auto *name : {"approveReview", "returnReview"}) {
            const auto *button = needItem(card, name);
            const auto *label = button->property("contentItem").value<QQuickItem *>();
            const auto font = label ? label->property("font").value<QFont>() : QFont{};
            check(button->height() == 34 && button->width() == (width == 1024 ? 296 : 404)
                && font.pixelSize() == 10 && font.weight() == QFont::DemiBold,
                "review actions must retain the compact Penpot geometry and type");
        }
    }
    check(needItem(card, "reviewDiffFeed")->height() == 356, "new event changed the height of the long diff");
    press(needItem(card, "showNewDiff"));
    check(workspace.taskChanges(id).isEmpty() && card->property("disclosedChanges").toList().size() == 1,
          "new event disclosure did not open its own selection");
    card->setProperty("section", 1);
    QTest::qWait(110);
    press(needItem(card, "add_child"));
    auto *target = needItem(card, "add_childTarget");
    auto *popup = target->property("popup").value<QObject *>();
    check(popup && QMetaObject::invokeMethod(popup, "open"), "cannot open subtask selector");
    capture("subtask", 1024);
    QMetaObject::invokeMethod(popup, "close");
    card->setProperty("section", 2);
    QTest::qWait(120);
    press(needItem(card, "add_dependency"));
    auto *dependency = needItem(card, "add_dependencyTarget")->property("popup").value<QObject *>();
    check(dependency && QMetaObject::invokeMethod(dependency, "open"), "cannot open dependency selector");
    capture("dependency", 1360);
    QMetaObject::invokeMethod(dependency, "close");
    card->setProperty("section", 0);
    press(needItem(card, "showChanges"));
    capture("description", 1024);
#ifdef Q_OS_MACOS
    auto *picker = card->findChild<QObject *>("attachmentPicker");
    check(picker && QMetaObject::invokeMethod(picker, "open"), "cannot open attachment dialog");
    QTest::qWait(250);
    const bool native = captureNativeOpenPanel(shots);
    QMetaObject::invokeMethod(picker, "close");
    check(native, "attachment picker did not open a native NSOpenPanel");
#endif
    qInfo("PASS native diff captures, numbered YAML rows, 125 changes and isolated new events");
}

void exerciseMaintenance(QQuickWindow *window, const QDir &shots)
{
    QTemporaryDir fixture, backup, commands;
    check(fixture.isValid() && backup.isValid() && commands.isValid(), "could not isolate maintenance test");
    const QDir root(fixture.path());
    const auto index = root.filePath("ergasis.yaml");
    const auto parent = root.filePath("ergasis/QA-001.yaml");
    const auto child = root.filePath("ergasis/QA-002.yaml");
    const auto third = root.filePath("ergasis/QA-003.yaml");
    const auto privateFile = root.filePath("ergasis/QA-001/private.txt");
    const auto shared = root.filePath("ergasis/QA-001/shared.txt");
    const QByteArray indexed =
        "schema_version: 1\nproject: {name: Maintenance, prefix: QA}\nnext_number: 4\n"
        "tasks: {QA-001: ergasis/QA-001.yaml, QA-002: ergasis/QA-002.yaml, QA-003: ergasis/QA-003.yaml}\n";
    check(root.mkpath("ergasis/QA-001"), "could not create test attachment folder");
    const QString shot = "ergasis/QA-001/QA-001-round-1-1.png";
    const QString sharedShot = "ergasis/QA-001/QA-001-round-1-2.png";
    replace(root.filePath(shot), "own capture");
    replace(root.filePath(sharedShot), "shared capture");
    replace(index, indexed);
    replace(parent, "id: QA-001\ncaption: Родитель\nstatus: completed\nlinks: {subtasks: [QA-002]}\n"
                    "reviews: [{screenshots: [{path: ergasis/QA-001/QA-001-round-1-1.png}, {path: ergasis/QA-001/QA-001-round-1-2.png}]}]\n"
                    "attachments: [ergasis/QA-001/private.txt, ergasis/QA-001/shared.txt]\n");
    replace(child, "id: QA-002\ncaption: Дочерняя\nstatus: backlog\n");
    replace(third, "id: QA-003\ncaption: Третья\nstatus: backlog\nreviews:\n"
                   "  - files: {ergasis/QA-001/shared.txt: placeholder, ergasis/QA-001/QA-001-round-1-2.png: shared, ergasis/QA-003/QA-003-round-1-1.png: other}\n");
    replace(privateFile, "private backup fixture");
    replace(shared, "shared backup fixture");
    act(window, "openProject", QUrl::fromLocalFile(root.absolutePath()));
    act(window, "showTask", "QA-001");
    auto *scene = window->contentItem();
    auto *card = needItem(scene, "card-QA-001");
    auto *controller = card->property("controller").value<CardController *>();
    check(controller && controller->prepareDeletion().value("blockingTask").toString() == "QA-002",
          "unfinished legacy child did not prevent deletion");
    check(contents(index) == indexed && QFile::exists(parent), "preview modified project");

    act(window, "showTask", "QA-002");
    card = needItem(scene, "card-QA-002");
    card->setProperty("section", 2);
    press(needItem(card, "add_dependency"));
    auto *target = needItem(card, "add_dependencyTarget");
    check(target->property("currentValue").toString() == "QA-001", "relation chooser did not select local task");
    check(QMetaObject::invokeMethod(target, "activated", Q_ARG(int, 0)), "choose dependency");
    auto loaded = Project::load(root.absolutePath());
    check(values(loaded.find("QA-002")->data["links"]["depends_on"]) == QStringList{"QA-001"}
          && values(loaded.find("QA-001")->data["links"]["blocks"]) == QStringList{"QA-002"}, "dependency was not mirrored");
    controller = card->property("controller").value<CardController *>();
    check(!controller->editRelation("add_block", "QA-001") && controller->message().contains("cycle"),
          "inverse dependency cycle was accepted");
    check(controller->editRelation("parent", "QA-003"), "legacy parent could not be moved");
    loaded = Project::load(root.absolutePath());
    check(values(loaded.find("QA-001")->data["links"]["subtasks"]).isEmpty()
          && value(loaded.find("QA-002")->data["links"]["parent"]) == "QA-003"
          && values(loaded.find("QA-003")->data["links"]["children"]) == QStringList{"QA-002"}, "parent move was not mirrored");

    act(window, "showTask", "QA-001");
    card = needItem(scene, "card-QA-001");
    controller = card->property("controller").value<CardController *>();
    check(!controller->prepareDeletion().value("error").toString().isEmpty(), "deletion without Git backup was allowed");
    check(contents(index) == indexed && QFile::exists(privateFile), "failed backup check modified project");
    check(QDir(backup.path()).mkpath("ergasis/QA-001"), "could not create backup fixture");
    for (const auto &path : {"ergasis.yaml", "ergasis/QA-001.yaml", "ergasis/QA-001/private.txt"})
        replace(backup.filePath(path), contents(root.filePath(path)));
    const auto oldPath = qgetenv("PATH");
    const auto git = commands.filePath("git");
    replace(git, R"SH(#!/bin/sh
case "$1" in
    rev-parse) printf '%s\n' aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa ;;
    --literal-pathspecs)
        [ -f "$ERGASIS_SMOKE_BACKUP/$5" ] || exit 0
        printf '100644 blob test\t%s\n' "$5" ;;
    show) /bin/cat "$ERGASIS_SMOKE_BACKUP/${2#*:}" ;;
    *) exit 1 ;;
esac
)SH");
    check(QFile::setPermissions(git, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner), "could not enable Git verifier fixture");
    qputenv("PATH", commands.path().toUtf8() + ":" + oldPath);
    qputenv("ERGASIS_SMOKE_BACKUP", backup.path().toUtf8());
    check(!controller->prepareDeletion().value("error").toString().isEmpty(), "unbacked capture allowed");
    replace(backup.filePath(shot), contents(root.filePath(shot)));
    auto plan = controller->prepareDeletion();
    check(!plan.value("token").toString().isEmpty() && plan.value("files").toStringList().size() == 3
          && plan.value("files").toStringList().contains(shot)
          && plan.value("files").toStringList().contains("ergasis/QA-001/private.txt"),
          "preview failed to retain shared attachment");
    replace(privateFile, "updated since backup");
    check(!controller->confirmDeletion(plan.value("token").toString()) && contents(index) == indexed && QFile::exists(parent),
          "stale backup modified project");
    replace(privateFile, contents(backup.filePath("ergasis/QA-001/private.txt")));
    press(needItem(card, "taskActions"));
    QQuickItem *remove = needItem(scene, "requestDeleteTask");
    check(window->grabWindow().save(shots.filePath("task-menu.png")), "task menu capture");
    check(QMetaObject::invokeMethod(remove, "triggered"), "delete menu did not open confirmation");
    QTest::qWait(160);
    check(QFile::exists(parent), "opening confirmation deleted card");
    check(window->grabWindow().save(shots.filePath("delete-confirmation.png")), "delete confirmation capture");
    QTest::qWait(1050);
    press(needItem(scene, "confirmDeleteTask"));
    qputenv("PATH", oldPath);
    qunsetenv("ERGASIS_SMOKE_BACKUP");
    loaded = Project::load(root.absolutePath());
    check(!loaded.find("QA-001") && !QFile::exists(parent) && !QFile::exists(privateFile) && QFile::exists(shared)
          && !QFile::exists(root.filePath(shot)) && QFile::exists(root.filePath(sharedShot)),
          "confirmed deletion did not preserve ownership boundaries");
    check(values(loaded.find("QA-002")->data["links"]["depends_on"]).isEmpty(), "deletion left reverse relation");
    check(contents(index).contains("next_number: 4"), "deletion reused task number");

    const auto beforeIndex = contents(index);
    const auto beforeChild = contents(child);
    auto deletedIndex = YAML::Load(beforeIndex.toStdString());
    deletedIndex["tasks"].remove("QA-002");
    const auto afterIndex = QByteArray::fromStdString(YAML::Dump(deletedIndex));
    const auto beforeThird = contents(third);
    auto updatedThird = YAML::Load(beforeThird.toStdString());
    updatedThird["links"].remove("children");
    const auto afterThird = QByteArray::fromStdString(YAML::Dump(updatedThird));
    const auto journal = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("transactions/" + QString::fromLatin1(hash(root.canonicalPath().toUtf8())) + ".json");
    const auto row = [](const char *path, const QByteArray &before, const QJsonValue &after) {
        return QJsonObject{{"path", path}, {"before", QString::fromLatin1(hash(before))}, {"after", after}};
    };
    replace(index, afterIndex);
    replace(journal, QJsonDocument(QJsonArray{
        row("ergasis.yaml", beforeIndex, QString::fromLatin1(afterIndex.toBase64())),
        row("ergasis/QA-003.yaml", beforeThird, QString::fromLatin1(afterThird.toBase64())),
        row("ergasis/QA-002.yaml", beforeChild, QJsonValue::Null)
    }).toJson());
    replace(third, beforeThird + "# independent update\n");
    bool refusedRecovery = false;
    try {
        Project::load(root.absolutePath());
    } catch (const std::exception &error) {
        refusedRecovery = QString::fromUtf8(error.what()).contains("QA-003.yaml");
    }
    check(refusedRecovery && QFile::exists(child) && QFile::exists(journal), "divergent recovery modified data");
    replace(third, beforeThird);
    loaded = Project::load(root.absolutePath());
    check(!loaded.find("QA-002") && !QFile::exists(child) && !QFile::exists(journal) && contents(third) == afterThird,
          "interrupted deletion was not recovered");
}

void testTileCounters(QQuickItem *tile, const QString &id, const QString &files, const QString &comments)
{
    auto checkCounter = [&](const QString &iconName, const QString &labelName,
                            const QString &count, const QString &prefix) {
        auto *icon = needItem(tile, iconName + id);
        auto *label = needItem(tile, labelName + id);
        check(icon->isVisible() && icon->property("paintedWidth").toReal() > 0
              && label->isVisible() && label->property("text").toString() == count,
              "counter must show a loaded icon and only the number");
        auto *accessible = QAccessible::queryAccessibleInterface(label);
        check(accessible && accessible->text(QAccessible::Name) == prefix + count,
              "missing accessible counter name");
        check(icon->x() + icon->width() <= label->x()
              && label->mapToItem(tile, QPointF(label->width(), label->height())).x() <= tile->width() - 10,
              "counter overlap or clipping");
    };
    checkCounter("tileFileIcon-", "tileFiles-", files, "Files ");
    checkCounter("tileCommentIcon-", "tileComments-", comments, "Comments ");
    auto *fileCount = needItem(tile, "tileFiles-" + id);
    check(fileCount->x() + fileCount->width() < needItem(tile, "tileCommentIcon-" + id)->x(),
          "comment icon overlaps file count");
}

// A resize or model replacement can leave a delegate with a provisional layout
// until Qt Quick polishes the next frames. Sample the intended visible delegate
// after real rendered frames, without changing the geometry assertions below.
QQuickItem *waitForStableTile(QQuickWindow *window, const QString &status, const QString &id)
{
    QElapsedTimer timeout;
    timeout.start();
    QPointer<QQuickItem> previousTile;
    QList<QRectF> previousGeometry;
    int stableFrames = 0;
    const QStringList parts{"tileFileIcon-", "tileFiles-", "tileCommentIcon-", "tileComments-", "tileTags-"};
    while (timeout.elapsed() < 2500) {
        QTest::qWait(50);
        check(!window->grabWindow().isNull(), "could not render a tile frame");
        auto *lane = item(window->contentItem(), "boardLane-" + status);
        auto *tile = lane ? item(lane, "boardTask-" + id) : nullptr;
        QList<QRectF> geometry;
        if (lane && lane->isVisible() && tile && tile->isVisible()
                && tile->width() > 0 && tile->height() > 0) {
            geometry.append(tile->mapRectToItem(lane, tile->boundingRect()));
            for (const auto &name : parts) {
                if (auto *part = item(tile, name + id))
                    geometry.append(part->mapRectToItem(tile, part->boundingRect()));
            }
        }
        if (geometry.size() != parts.size() + 1) {
            previousTile.clear();
            previousGeometry.clear();
            stableFrames = 0;
            continue;
        }
        stableFrames = tile == previousTile && geometry == previousGeometry ? stableFrames + 1 : 1;
        previousTile = tile;
        previousGeometry = geometry;
        if (stableFrames >= 3)
            return tile;
    }
    throw std::runtime_error(qPrintable("tile layout did not settle: " + status + " / " + id));
}

void testTileModes(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    auto *scene = window->contentItem();
    const QString id = "СВ-32";
    const auto path = root.filePath("ergasis/" + id + ".yaml");
    const auto original = contents(path);
    for (const QByteArray status : {"backlog", "planned", "blocked", "in_review", "in_progress"}) {
        window->resize(status == "planned" ? QSize(810, 550) : QSize(1360, 850));
        auto data = original;
        data.replace("status: in_progress", "status: " + status);
        if (status == "blocked") {
            data.replace("parent: СВ-12", "parent: СВ-12, blocked_reason: Ждём данные от финансового отдела");
            data.replace("Май]", "Май, Склад, Срочно, Проверка, Сводка, Аналитика, Продажи]");
        }
        replace(path, data);
        workspace.refresh();
        QTest::qWait(180);
        for (bool split : {false, true}) {
            if (split)
                act(window, "showTask", id);
            check(!window->property("boardSplit").toBool() && window->property("modalDrawer").toBool() == split, "D050 changed the underlay mode");
            auto *tile = waitForStableTile(window, QString::fromUtf8(status), id);
            testTileCounters(tile, id, "12", "4");
            auto *flow = needItem(tile, "tileTags-" + id);
            const QStringList tags{"Финансы", "Отчёты", "Май"};
            const QStringList inks{"#59d499", "#97c9f1", "#eab658"};
            for (int i = 0; i < tags.size(); ++i) {
                auto *chip = needItem(flow, "tileTag-" + id + "-" + QString::number(i));
                check(chip->isVisible() && chip->property("text").toString() == tags[i]
                      && chip->property("color").value<QColor>().name() == inks[i]
                      && chip->x() + chip->width() <= flow->width() + 1
                      && chip->y() + chip->height() <= flow->height() + 1,
                      "missing, clipped or incorrectly styled tag");
            }
            if (status == "backlog" || status == "in_progress")
                check(needItem(flow, "tileTag-СВ-32-2")->y() == 0, "overlay unexpectedly wrapped chip row");
            if (status == "blocked")
                check(needItem(flow, "tileTag-СВ-32-8")->y() > 0, "many tags must wrap");
            check(flow->mapToItem(tile, QPointF(0, flow->height())).y()
                  < needItem(tile, "tileFiles-" + id)->mapToItem(tile, QPointF()).y(),
                  "tags must precede file and comment counters");
            const auto mode = split ? "-split" : "-board";
            check(window->grabWindow().save(shots.filePath("tiles-" + QString::fromUtf8(status) + mode + ".png")),
                  "tile capture");
            if (split)
                act(window, "closeCard", id);
        }
    }
    waitForStableTile(window, "in_progress", "СВ-32");
    auto *next = waitForStableTile(window, "in_progress", "СВ-35");
    auto *first = needItem(scene, "boardTask-СВ-32");
    testTileCounters(next, "СВ-35", "0", "0");
    check(!needItem(next, "tileTags-СВ-35")->isVisible() && first->y() + first->height() <= next->y(),
          "empty tags or overlapping tiles");
    first->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Down);
    check(next->hasActiveFocus(), "navigation between tiles of different heights");
    qInfo("PASS board tags, counters, accessible names, statuses and both panel modes");
}

void testBoardRead(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots, bool restart)
{
    check(QTest::qWaitForWindowExposed(window), "board window");
    auto *scene = window->contentItem();
    auto *button = needItem(scene, "markAllAsRead");
    const auto other = QUrl::fromLocalFile(root.absoluteFilePath("../other"));
    const QStringList ids{"QA-001", "QA-002", "QA-003", "QA-004", "QA-005", "QA-006"};
    const auto edit = [&](const QString &id, const QByteArray &title) {
        const auto path = workspace.current() + "/ergasis/" + id + ".yaml";
        replace(path, contents(path).replace("Initial", title));
    };
    const auto verifyRead = [&] {
        check(!button->isEnabled(), "read button still enabled");
        for (const auto &id : ids)
            check(workspace.taskChanges(id).size() == (id == "QA-006" ? 1 : 0), "wrong board scope");
    };
    check(button->isVisible() && !button->isEnabled(), "initial board action");
    if (restart) {
        verifyRead();
        check(workspace.openProject(other) && workspace.taskChanges("QA-001").size() == 1,
              "other project lost its events");
        qInfo("PASS board checkpoint across process restart and project isolation");
        return;
    }
    check(workspace.openProject(other), "other project");
    edit("QA-001", "Other");
    workspace.refresh();
    check(workspace.openProject(QUrl::fromLocalFile(root.absolutePath())), "original project");
    const auto inactiveTask = root.absoluteFilePath("../other/ergasis/QA-003.yaml");
    const auto original = contents(inactiveTask);
    replace(inactiveTask, QByteArray(original).replace("in_progress", "in_review"));
    check(QTest::qWaitFor([&] {
        const auto row = workspace.projects().last().toMap();
        return row.value("progress").toInt() == 0 && row.value("review").toInt() == 2;
    }, 3500), "inactive project status counts did not update");
    check(workspace.projects().first().toMap().value("progress").toInt() == 1
          && workspace.current() == root.absolutePath(), "inactive update affected selection");
    replace(inactiveTask, original + "links: {blocked_reason: Waiting}\n");
    workspace.refresh();
    check(workspace.projects().last().toMap().value("progress").toInt() == 0
          && workspace.projects().last().toMap().value("review").toInt() == 1, "blocked task was counted");
    replace(inactiveTask, "id: [broken");
    const auto inactiveError = [&] { return workspace.projects().last().toMap().contains("error"); };
    check(QTest::qWaitFor(inactiveError, 3500), "inactive project error missing");
    replace(inactiveTask, original);
    check(QTest::qWaitFor([&] { return !inactiveError(); }, 3500), "in-place repair was not detected");
    for (const auto &id : ids)
        edit(id, "Updated");
    workspace.refresh();
    for (const auto &id : ids)
        check(workspace.taskChanges(id).size() == 1, "initial event not counted");
    const auto path = root.filePath("ergasis/QA-005.yaml");
    replace(path, contents(path) + "description: Added later\n");
    workspace.refresh();
    check(workspace.taskChanges("QA-005").size() == 2, "second event lost");
    auto *search = needItem(scene, "search");
    search->setProperty("text", "Updated");
    check(!button->isVisible(), "board action visible in search");
    search->setProperty("text", "");
    const auto capture = [&](const QString &name) {
        QTest::qWait(180);
        check(window->grabWindow().save(shots.filePath("board-read-" + name + ".png")), "board read capture");
    };
    check(!needItem(scene, "projectAvatar-Taxis")->isVisible()
          && needItem(scene, "projectAvatar-Oddsund")->property("text") == "OD", "project avatars");
    check(needItem(scene, "projectUnread-Taxis")->isVisible()
          && needItem(scene, "projectUnread-Oddsund")->isVisible(), "project badge with logo and fallback");
    capture("aligned");
    const auto checkProjectCounts = [&](QQuickItem *row) {
        const auto center = [row](QQuickItem *part) {
            return part->mapToItem(row, part->boundingRect().center()).y();
        };
        for (auto name : {"projectProgressCount", "projectReviewCount"}) {
            auto *counter = needItem(row, name);
            auto *icon = needItem(counter, "projectCountIcon");
            auto *digits = needItem(counter, "projectCountValue");
            const auto count = counter->property("count").toInt();
            check(digits->property("text").toString() == (count ? QString::number(count) : QString("–")), "wrong empty count");
            check(icon->size() == QSizeF(12, 12) && icon->property("paintedWidth").toReal() == 12
                  && qAbs(center(icon) - center(digits)) <= 0.5
                  && qAbs(center(icon) - row->height() / 2) <= 0.5
                  && qAbs(digits->x() - icon->x() - icon->width() - 3) < 0.01,
                  "project status alignment or spacing");
        }
    };
    checkProjectCounts(needItem(scene, "project-Taxis"));
    checkProjectCounts(needItem(scene, "project-Oddsund"));
    const auto crowded = root.filePath("ergasis/QA-004.yaml");
    auto data = contents(crowded) + "comments:\n";
    int total = 1;
    for (const int count : {12, 99, 100, 999, 1000}) {
        while (total < count)
            data += "  - {body: Message " + QByteArray::number(++total) + "}\n";
        replace(crowded, data);
        workspace.refresh();
        for (const bool split : {false, true}) {
            if (split)
                act(window, "showTask", "QA-004");
            QTest::qWait(90);
            auto *target = needItem(scene, "events-QA-004");
            auto *dot = needItem(target, "badgeCircle");
            auto *number = needItem(dot, "badgeNumber");
            auto *label = QAccessible::queryAccessibleInterface(target);
            check(label && label->text(QAccessible::Name).contains("QA-004")
                  && label->text(QAccessible::Name).contains(QString::number(count)), "badge accessible name");
            check(target->isVisible() && target->width() >= 24 && target->height() >= 24
                  && number->property("text").toString() == QString::number(count)
                  && number->width() <= dot->width() && dot->width() <= target->width()
                  && dot->width() == dot->height() && (count < 100 ? dot->width() == 16 : count < 1000 ? dot->width() == 20
                      : dot->width() >= number->width() + 6)
                  && QFontInfo(number->property("font").value<QFont>()).family() == "JetBrains Mono", "event count clipped");
            if (count == 12 || count == 1000)
                capture(QString::number(count) + (split ? "-split" : "-board"));
            if (count == 1000) {
                for (const QString &digits : {QString("9999"), QString("10000")}) {
                    target->setProperty("text", digits);
                    QTest::qWait(40);
                    check(number->width() + 6 <= dot->width() && dot->width() <= target->width()
                          && target->y() >= 0 && target->x() + target->width() <= target->parentItem()->width(),
                          "large badge outside hit area");
                }
                // D050 retains the underlay delegate; undo this synthetic width probe
                // rather than relying on a split layout to reconstruct the item.
                target->setProperty("text", QString::number(count));
                QTest::qWait(40);
                check(number->property("text").toString() == QString::number(count), "badge fixture did not restore count");
            }
            if (split)
                act(window, "closeCard", "QA-004");
        }
    }
    qInfo("PASS badge boundaries in both modes at %g scale", window->devicePixelRatio());
    capture("full");
    auto *badge = needItem(scene, "events-QA-001");
    check(badge->isVisible() && badge->property("text").toString() == "1", "single event missing");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, badge->mapToScene(QPointF(15, 9)).toPoint());
    QTest::qWait(220);
    capture("badge");
    check(workspace.taskChanges("QA-001").isEmpty() && workspace.taskChanges("QA-005").size() == 2
          && needItem(scene, "card-QA-001")->property("changesExpanded").toBool(),
          "protruding badge did not disclose just this task");
    auto *draft = needItem(needItem(scene, "card-QA-001"), "caption");
    draft->setProperty("text", "Local draft");
    needItem(needItem(scene, "card-QA-001"), "commentEditor")->setProperty("text", "Private draft");
    act(window, "pin", "QA-001");
    press(needItem(needItem(scene, "card-QA-001"), "hideTask"));
    check(needItem(scene, "sidebar")->isVisible() && needItem(scene, "card-QA-001")->property("pinned").toBool(),
          "brand failed to preserve the drawer as a tab");
    check(!needItem(scene, "events-QA-001")->isVisible(), "zero badge is visible");
    press(needItem(scene, "project-Oddsund"));
    check(window->property("confirmTitle").toString() == "Switch project", "no draft guard");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(150);
    check(workspace.current() == root.absolutePath() && draft->property("text") == "Local draft",
          "cancelled project switch lost the draft");
    const auto pinnedPath = root.filePath("ergasis/QA-001.yaml");
    replace(pinnedPath, contents(pinnedPath) + "description: Pinned update\n");
    workspace.refresh();
    QTest::qWait(160);
    auto *pinnedBadge = needItem(scene, "events-QA-001");
    pinnedBadge->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(150);
    check(window->property("activeId") == "QA-001" && workspace.taskChanges("QA-001").isEmpty()
          && draft->property("text") == "Local draft", "keyboard badge lost draft or missed pinned card");
    press(needItem(needItem(scene, "card-QA-001"), "hideTask"));
    act(window, "showTask", "QA-005");
    for (int width : {1360, 1024, 810}) {
        window->resize(width, width == 810 ? 550 : 850);
        capture(QString::number(width));
        const auto pos = button->mapToScene(QPointF());
        check(!button->isEnabled() && window->property("modalDrawer").toBool(),
              "covered Board read action accessible under D050 overlay");
        act(window, "closeCard", "QA-005");
        check(button->isEnabled() && button->size() == QSizeF(116, 28)
              && button->mapToScene(QPointF()) == pos, "Board read action did not restore at identical position");
        if (width != 810) act(window, "showTask", "QA-005");
    }
    const auto history = contents(path);
    // A regular file cannot be used as the parent directory of the settings file.
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("ergasis.yaml"));
    workspace.markBoardChangesRead();
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("../settings"));
    check(button->isEnabled() && workspace.taskChanges("QA-005").size() == 2
          && workspace.message().contains("Try again"), "failed write did not allow retry");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      button->mapToScene(button->boundingRect().center()).toPoint());
    capture("after");
    verifyRead();
    check(workspace.message().isEmpty() && contents(path) == history, "retry failed or modified history");
    replace(path, QByteArray(history).replace("Updated", "Later"));
    check(QTest::qWaitFor([&] { return button->isEnabled(); }, 3000)
          && workspace.taskChanges("QA-005").size() == 1, "new event lost or old events returned");
    auto *previous = button->nextItemInFocusChain(false);
    previous->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Tab);
    check(button->hasActiveFocus(), "Tab missed board action");
    QTest::keyClick(window, Qt::Key_Space);
    verifyRead();
    previous->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Tab);
    check(!button->hasActiveFocus(), "Tab focused disabled action");
    const auto indexPath = root.absoluteFilePath("../other/ergasis.yaml");
    const auto originalIndex = contents(indexPath);
    auto dense = QByteArray(originalIndex).replace("Oddsund", "A very long project name for the sidebar");
    const auto fifth = root.absoluteFilePath("../other/ergasis/QA-005.yaml");
    const auto reviewData = contents(fifth);
    replace(fifth, QByteArray(reviewData).replace("in_review", "in_progress"));
    for (int i = 7; i <= 15; ++i) {
        const auto key = QString("QA-%1").arg(i, 3, 10, QChar('0')).toUtf8();
        dense += "  " + key + ": ergasis/" + key + ".yaml\n";
        replace(root.absoluteFilePath("../other/ergasis/" + key + ".yaml"),
                "id: " + key + "\ncaption: Active\nstatus: in_progress\n");
    }
    replace(indexPath, dense.replace("next_number: 7", "next_number: 16"));
    workspace.refresh();
    press(needItem(scene, "brandButton"));
    auto *longRow = needItem(scene, "project-A very long project name for the sidebar");
    check(needItem(longRow, "projectAvatar-A very long project name for the sidebar")->property("text") == "AV",
          "avatar included whitespace");
    checkProjectCounts(longRow);
    auto *accessibleRow = QAccessible::queryAccessibleInterface(longRow);
    check(accessibleRow && accessibleRow->text(QAccessible::Name).contains("In Progress 11, In Review 0"),
          "incorrect project counts or accessible labels");
    check(accessibleRow->text(QAccessible::Name).contains("Unread events")
          && needItem(longRow, "projectUnread-A very long project name for the sidebar")->isVisible(),
          "unread count missing from project accessible name or long row");
    capture("long");
    replace(indexPath, originalIndex);
    replace(fifth, reviewData);
    workspace.refresh();
    qInfo("PASS board read in five lanes, search, split, mouse, history, new event and keyboard");
}

void testGallery(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots, const QString &mode)
{
    check(QTest::qWaitForWindowExposed(window), "gallery window");
    const auto activate = [&] {
        window->requestActivate();
        check(QTest::qWaitForWindowActive(window, 3000), "gallery window inactive");
    };
    activate();
    auto *scene = window->contentItem();
    const bool legacy = mode == "--gallery-legacy";
    act(window, "showTask", legacy ? "TX-018" : "QA-024");
    auto *card = needItem(scene, legacy ? "card-TX-018" : "card-QA-024");
    auto *controller = card->property("controller").value<CardController *>();
    auto *scroll = needItem(card, "cardScroll");
    const auto capture = [&](const QString &name) {
        QTest::qWait(120);
        check(window->grabWindow().save(shots.filePath(name + ".png")), "gallery capture");
    };
    if (legacy || mode == "--gallery-report" || mode == "--gallery-accepted") {
        if (legacy || mode == "--gallery-accepted")
            card->setProperty("section", 4);
        QTest::qWait(250);
        const auto rounds = controller->card()["rounds"].toList();
        const auto latest = rounds.first().toMap();
        check(latest["checksums"].toString().contains(".png"), "missing PNG hashes");
        auto *picture = needItem(card, "illustration-2");

        if (legacy) {
            // Render the actual README header copied to the disposable project.
            QTextDocument header;
            header.setBaseUrl(QUrl::fromLocalFile(root.absolutePath() + "/"));
            header.setHtml(QString::fromUtf8(contents(root.filePath("README.md"))).section('\n', 0, 0)
                           + "<h2>Taxis · Project structure for Codex</h2>");
            header.setTextWidth(500);
            QImage page(500, 180, QImage::Format_ARGB32_Premultiplied);
            page.fill(Qt::white);
            QPainter painter(&page);
            header.drawContents(&painter);
            painter.end();
            check(page.save(root.filePath("readme.png")), "README illustration");
            const auto hashes = latest["checksums"].toString();
            check(hashes.contains("taxis-phalanx-readme.png") && hashes.contains("ergasis-phalanx-v2.png"),
                  "missing legacy logos");
        } else {
            check(needItem(card, "report-title")->property("text").toString() == "Два логотипа «Фаланги»",
                  "Markdown heading");
            check(needItem(card, "gallery-2")->property("frame").toMap()["shot"].toInt() == 1,
                  "filtered screenshot index");
            check(rounds.size() == 2, "missing prior discussion");
        }
        for (int width : {1024, 1360}) {
            window->resize(width, 850);
            QTest::qWait(180);
            if (legacy || mode == "--gallery-accepted")
                scroll->setProperty("contentY", scroll->property("contentY").toReal()
                                    + picture->mapToScene(QPointF()).y() - 160);
            capture(mode.mid(10) + "-" + QString::number(width));
        }
        check(picture->property("valid").toBool(), "missing inline image");
        const auto y = scroll->property("contentY").toReal();
        auto *trigger = needItem(picture, "enlargeIllustration");
        press(trigger);
        auto *viewer = needItem(scene, "screenshotViewer");
        check(viewer->isVisible(), "illustration enlargement");
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::qWait(160);
        check(!viewer->isVisible() && qAbs(scroll->property("contentY").toReal() - y) < 1,
              "illustration return");
        if (mode == "--gallery-report")
            check(controller->decide("2", true, "Checked"), "report approval");
        return;
    }
    if (mode == "--gallery-history") {
        card->setProperty("section", 4);
        QTest::qWait(180);
        auto *past = needItem(card, "gallery-2");
        check(past->isVisible() && past->property("valid").toBool(), "history lost evidence");
        check(!needItem(card, "gallery-1")->isVisible(), "empty history gallery");
        press(needItem(past, "enlargeScreenshot"));
        check(needItem(scene, "screenshotViewer")->isVisible(), "history enlargement");
        capture("history");
        return;
    }
    auto *gallery = needItem(card, "gallery-2");
    auto *approve = needItem(card, "approveReview");
    if (mode == "--gallery-mixed") {
        const auto frame = [&] { return gallery->property("frame").toMap()["shot"].toInt(); };
        check(gallery->property("count").toInt() == 2 && frame() == 0, "first remaining frame");
        const auto firstImage = gallery->property("capture").toMap()["source"].toString();
        press(needItem(gallery, "nextScreenshot"));
        check(gallery->property("capture").toMap()["source"].toString() != firstImage, "duplicate image");
        press(needItem(gallery, "enlargeScreenshot"));
        auto *viewer = needItem(scene, "screenshotViewer");
        check(viewer->isVisible() && needItem(viewer, "fullScreenshotCaption")->property("text") == "last",
              "wrong enlarged frame");
        press(needItem(viewer, "closeScreenshot"));
        check(frame() == 2 && gallery->property("valid").toBool(), "skipped wrong frame");
        press(needItem(gallery, "previousScreenshot"));
        check(frame() == 0, "reverse selection");
        return;
    }
    if (mode == "--gallery-error") {
        check(!approve->isEnabled() && needItem(gallery, "screenshotError")->isVisible(), "tampered frame");
        capture(QFile::exists(root.filePath("ergasis/QA-024/QA-024-round-2-1.png")) ? "changed" : "missing");
        press(needItem(gallery, "nextScreenshot"));
        check(gallery->property("valid").toBool() && !approve->isEnabled(), "other frame after tamper");
        auto *note = needItem(card, "reviewNote");
        note->setProperty("text", "Replace this image");
        check(needItem(card, "returnReview")->isEnabled(), "cannot return a changed capture");
        return;
    }
    const auto count = gallery->property("count").toInt();
    auto *note = needItem(card, "reviewNote");
    for (int width : {1024, 1360}) {
        window->resize(width, 850);
        scroll->setProperty("contentY", 0);
        QTest::qWait(200);
        const auto name = QString("gallery-%1-%2").arg(count).arg(width);
        check(gallery->isVisible() == (count > 0) && approve->isEnabled(), "gallery visibility or approval");
        capture(name);
        if (!count)
            continue;
        check(gallery->property("valid").toBool(), "valid png not loaded");
        auto *preview = needItem(gallery, "screenshotPreview");
        auto *next = needItem(gallery, "nextScreenshot");
        auto *caption = needItem(gallery, "screenshotCaption");
        check(next->isVisible() == (count > 1), "single image navigation");
        const int expectedDrawer = width == 1024 ? 820 : 666;
        // An 820 px overlay uses the existing two-column review grid.
        const int expectedPreview = width == 1024 ? 403 : expectedDrawer - 48;
        check(card->width() == expectedDrawer && preview->width() == expectedPreview,
              qPrintable(QString("gallery width %1 in drawer %2").arg(preview->width()).arg(card->width())));
        check(count == 1 || caption->mapToScene(QPointF(0, caption->height())).y()
              <= next->mapToScene(QPointF()).y(), "caption overlaps controls");
        if (count > 1) {
            press(needItem(gallery, "previousScreenshot"));
            check(gallery->property("position").toInt() == count - 1, "wrap to last");
            press(next);
            check(gallery->property("position").toInt() == 0, "wrap to first");
            for (int i = 0; i < count / 2; ++i)
                press(next);
            check(gallery->property("position").toInt() == count / 2, "middle");
            gallery->setProperty("position", 0);
        }
        const auto y = qMin(42., qMax(0., scroll->property("contentHeight").toReal() - scroll->height()));
        scroll->setProperty("contentY", y);
        auto *trigger = needItem(gallery, "enlargeScreenshot");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          trigger->mapToScene(trigger->boundingRect().center()).toPoint());
        QTest::qWait(160);
        auto *viewer = needItem(scene, "screenshotViewer");
        check(viewer->isVisible(), "opening viewer");
        QTest::keyClick(window, Qt::Key_Right);
        QTest::qWait(120);
        check(gallery->property("position").toInt() == (count > 1 ? 1 : 0), "viewer switch");
        capture(name + "-zoom");
        activate();
        check(needItem(viewer, "fullScreenshotCaption")->width() > width - 240, "zoom caption squeezed");
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::qWait(160);
        check(QTest::qWaitFor([&] { return !viewer->isVisible(); }, 1500), "close viewer");
        check(QTest::qWaitFor([&] { return trigger->hasActiveFocus(); }, 1500), "restore gallery focus");
        check(approve->isEnabled(), "approval disabled on return");
        check(qAbs(scroll->property("contentY").toReal() - y) < 1, "lost scroll");
        gallery->setProperty("position", 0);
        activate();
        needItem(card, "reviewFilesToggle")->forceActiveFocus();
        check(needItem(card, "reviewFilesToggle")->hasActiveFocus(), "files toggle focus");
        QTest::keyClick(window, Qt::Key_Space);
        QTest::qWait(100);
        check(needItem(card, "reviewFilesToggle")->property("checked").toBool(), "files toggle");
        activate();
        needItem(card, "reviewFilesToggle")->forceActiveFocus();
        check(needItem(card, "reviewFilesToggle")->hasActiveFocus(), "files toggle focus");
        QTest::keyClick(window, Qt::Key_Space);
        QTest::qWait(100);
    }
    if (count == 2) {
        note->setProperty("text", "Keep this draft");
        QTest::qWait(100);
        press(needItem(gallery, "screenshotPreview"));
        auto *viewer = needItem(scene, "screenshotViewer");
        check(viewer->isVisible(), "preview click");
        auto p = Project::load(root.absolutePath());
        const auto task = *p.find("QA-024");
        const auto version = [&] { return controller->card()["rounds"].toList().first().toMap()["version"].toString(); };
        const auto original = version();
        auto data = YAML::Clone(task.data);
        data["reviews"][1]["screenshots"][0]["caption"] = "New label";
        auto updated = p.save(task, data);
        workspace.refresh();
        QTest::qWait(120);
        check(!viewer->isVisible() && !approve->isEnabled(), "stale caption in viewer");
        check(controller->reloadReview() && version() != original, "caption version");
        const auto relabeled = version();
        auto list = data["reviews"][1]["screenshots"];
        auto first = YAML::Clone(list[0]);
        list[0] = YAML::Clone(list[1]);
        list[1] = first;
        updated = p.save(updated, data);
        check(controller->reloadReview() && version() != relabeled, "order version");
        press(needItem(gallery, "enlargeScreenshot"));
        p.requestReview(updated, "New round", {"Card.qml", "design.png"}, "AI");
        workspace.refresh();
        QTest::qWait(120);
        check(!viewer->isVisible() && !controller->decide("2", true, ""), "stale round accepted");
        check(controller->reloadReview() && note->property("text") == "Keep this draft", "lost review note");
        check(controller->decide("3", true, "Checked"), "new round approval");
    }
    qInfo("PASS screenshots %d", count);
}

void testBoardLinks(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    check(QTest::qWaitForWindowExposed(window), "links fixture window");
    auto *scene = window->contentItem();
    auto click = [&](QQuickItem *target) {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          target->mapToScene(target->boundingRect().center()).toPoint());
        QTest::qWait(90);
    };
    auto capture = [&](const QString &name) {
        check(window->grabWindow().save(shots.filePath("links-" + name + ".png")), "links capture");
    };
    testTileModes(window, workspace, root, shots);
    auto *popup = window->findChild<QObject *>("boardLinks");
    check(popup, "missing links popup");
    auto open = [&] { return popup->property("visible").toBool(); };
    auto *columns = needItem(scene, "boardColumns");
    const auto revealReviewLane = [&] {
        columns->setProperty("contentX", qMax(0.0, columns->property("contentWidth").toReal() - columns->width()));
        QTest::qWait(120);
        check(!window->property("modalDrawer").toBool(), "links require the unblocked board");
    };
    for (int width : {1360, 1024}) {
        window->resize(width, 850);
        QTest::qWait(200);
        revealReviewLane();
        auto *tile = needItem(scene, "boardTask-СВ-24");
        auto *left = needItem(tile, "linksLeft-СВ-24");
        auto *right = needItem(tile, "linksRight-СВ-24");
        for (auto *button : {left, right}) {
            auto *icon = button->property("contentItem").value<QQuickItem *>();
            check(icon && icon->size() == QSizeF(8, 7) && icon->position() == QPointF(3, 3)
                  && icon->property("paintedWidth").toReal() == 8, "bad SVG or padding");
        }
        check(left->size() == QSizeF(14, 13) && right->size() == QSizeF(14, 13), "compact link geometry");
        check(left->property("linkCount").toInt() == 3 && right->property("linkCount").toInt() == 3,
              "mirrored relations, legacy subtasks or deduplication");
        check(!needItem(scene, "linksLeft-СВ-2026-00000037")->isVisible(), "unexpected parent button");
        auto *longId = needItem(scene, "tileId-СВ-2026-00000037");
        auto *longTag = needItem(scene, "tileTag-СВ-2026-00000037-0");
        auto *side = needItem(scene, "linksRight-СВ-2026-00000037");
        auto *longTile = needItem(scene, "boardTask-СВ-2026-00000037");
        check(longId->mapToItem(longTile, QPointF(longId->width(), 0)).x() <= side->mapToItem(longTile, QPointF()).x()
              && side->mapToItem(longTile, QPointF(side->width(), 0)).x() <= longTile->width() - 10,
              "ID overlaps link or pushes it outside the tile");
        check(!longTag->property("truncated").toBool() && longTag->property("lineCount").toInt() > 1
              && longTag->mapToItem(longTile, QPointF(longTag->width(), 0)).x() <= longTile->width() - 10
              && longTag->mapToItem(longTile, QPointF(0, longTag->height())).y()
                 < needItem(longTile, "tileFiles-СВ-2026-00000037")->mapToItem(longTile, QPointF()).y(),
              "long tag must wrap inside the tile above the counters");
        if (width == 1360) {
            check(!needItem(scene, "linksRight-СВ-32")->isVisible(), "unexpected children");
            check(!needItem(scene, "linksLeft-СВ-35")->isVisible()
                  && !needItem(scene, "linksRight-СВ-35")->isVisible(), "unlinked tile");
        }
        capture(QString::number(width));
        click(left);
        check(open() && item(scene, "linkTarget-СВ-12") && item(scene, "linkTarget-СВ-31"), "left groups");
        auto *body = needItem(scene, "linkMenuBody");
        check(body->size() == QSizeF(388, 228)
              && qAbs(body->mapToScene(QPointF()).y() - left->mapToScene(QPointF(0, 13)).y() - 4) <= 1,
              "menu must be placed 4 px below the button");
        capture("left-" + QString::number(width));
        click(left);
        check(!open(), "second link click did not dismiss the popup");
        left->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Tab);
        check(right->hasActiveFocus(), "Tab must reach the second link button");
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(120);
        check(open() && item(scene, "linkTarget-СВ-25") && item(scene, "linkTarget-СВ-18"), "right groups");
        capture("right-" + QString::number(width));
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::qWait(100);
        check(!open() && right->hasActiveFocus(), "Escape must restore the trigger");
    }
    click(needItem(scene, "linksRight-СВ-24"));
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(180);
    check(window->property("drawerId").toString() == "СВ-26", "open completed child via keyboard");
    act(window, "closeCard", "СВ-26");
    revealReviewLane();
    click(needItem(scene, "linksLeft-СВ-24"));
    click(needItem(scene, "linkTarget-СВ-12"));
    check(window->property("drawerId").toString() == "СВ-12", "open parent via mouse");
    act(window, "closeCard", "СВ-12");
    revealReviewLane();
    click(needItem(scene, "linksRight-СВ-24"));
    const auto index = root.filePath("ergasis.yaml");
    replace(index, contents(index).replace("  СВ-26: ergasis/СВ-26.yaml\n", ""));
    workspace.refresh();
    QTest::qWait(180);
    auto *deleted = needItem(scene, "linkTarget-СВ-26");
    check(open() && !deleted->isEnabled(), "removed target still active");
    capture("deleted");
    click(deleted);
    check(window->property("drawerId").toString().isEmpty(), "deleted target opened a card");
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(650, 90));
    check(!open(), "click outside did not close");
    const auto file = root.filePath("ergasis/СВ-24.yaml");
    replace(file, contents(file).split('\n').mid(0, 3).join('\n')
            + "\ntags: [LongUnbrokenTagName]\nlinks: {children: [СВ-25, СВ-27, СВ-28, СВ-29, СВ-30, СВ-2026-00000037, СВ-38]}\n");
    replace(root.filePath("ergasis/СВ-18.yaml"), "id: СВ-18\ncaption: Done\nstatus: completed\n");
    replace(root.filePath("ergasis/СВ-28.yaml"), "id: СВ-28\ncaption: A very long task title that wraps across lines in the popup\nstatus: completed\n");
    workspace.refresh();
    QTest::qWait(350);
    click(needItem(scene, "linksRight-СВ-24"));
    auto *list = needItem(scene, "linkMenuList");
    check(list->property("count").toInt() == 7 && list->property("contentHeight").toReal() > list->height(),
          "overflow list must scroll");
    for (int i = 0; i < 6; ++i)
        QTest::keyClick(window, Qt::Key_Down);
    QTest::qWait(180);
    check(list->property("currentIndex").toInt() == 6 && list->property("contentY").toReal() > 0, "last child");
    capture("scroll");
    QTest::keyClick(window, Qt::Key_Escape);
    // The full-width board has shorter tiles than the former split view. Populate enough
    // wrapped tags to put the following linked tile near the lower edge of the viewport.
    replace(file, contents(file).replace("tags: [LongUnbrokenTagName]",
            "tags: [LongUnbrokenTagName, Финансы, Отчётность, Согласование, Продажи, "
            "Планирование, Документация, Проверка, Остатки, Бухгалтерия, Архив, Сводка, "
            "Поступления, Выручка, Контроль, Результаты, Накладные, Реестр, Склад, Май]"));
    workspace.refresh();
    window->resize(1024, 550);
    QTest::qWait(250);
    revealReviewLane();
    auto *lower = needItem(scene, "linksRight-СВ-2026-00000037");
    // Wrapped tags change the preceding tile's height. Reveal the button near the bottom edge.
    auto *lane = needItem(scene, "boardLane-in_review");
    const auto offset = lower->mapToItem(lane, QPointF()).y() - (lane->height() - 36);
    if (offset > 0) {
        lane->setProperty("contentY", lane->property("contentY").toReal() + offset);
        QTest::qWait(100);
    }
    check(lower->mapToItem(lane, QPointF(0, lower->height())).y() <= lane->height(), "link outside viewport");
    click(lower);
    auto *body = needItem(scene, "linkMenuBody");
    check(open() && body->mapToScene(QPointF(0, body->height())).y() <= lower->mapToScene(QPointF()).y() - 3,
          "open above a button near the lower edge");
    capture("above");
    QTest::keyClick(window, Qt::Key_Escape);
    qInfo("PASS compact board links, keyboard, mouse, deletion, scroll and both widths");
}
}

static void testSession(Workspace &workspace, const QDir &root, bool restarted)
{
    const auto open = [&] { return qobject_cast<CardController *>(workspace.openCard("OS-012")); };
    auto *card = open();
    const auto saved = [&] { return *Project::load(root.absolutePath()).find("OS-012"); };
    const auto available = [&](const char *key) { return card->card()[key].toBool(); };
    check(card && !available("canUndo") && !available("canRedo"), "history leaked across sessions");
    if (restarted) {
        check(value(saved().data["type"]) == "epic", "restart lost classification");
        return;
    }
    const auto classify = [&](QString type) {
        return card->editMetadata(type, {}, {}, card->card()["revision"].toString());
    };
    check(classify("bug"), "first legacy type");
    workspace.closeCard(card);
    card = open();
    check(available("canUndo") && card->replay(false) && !saved().data["type"].IsDefined(), "legacy undo");
    check(card->replay(true) && value(saved().data["type"]) == "bug", "legacy redo");
    check(card->replay(false) && classify("epic") && !available("canRedo"), "new edit retained redo");
    check(card->setBlockedReason("Review") && card->replay(false) && card->replay(true), "manual blocker replay");
    check(card->replay(false), "clear blocker before link tests");
    auto data = Project::load(root.absolutePath());
    const auto a = data.createTask("First", "Session", "task", {}, "Test").id;
    const auto b = data.createTask("Second", "Session", "task", {}, "Test").id;
    workspace.refresh();
    auto *initiator = qobject_cast<CardController *>(workspace.openCard(a));
    check(initiator && initiator->changeStatus("planned") && initiator->replay(false)
          && initiator->replay(true), "planning replay");
    const auto links = [&] { return Project::load(root.absolutePath()).linkIndex(); };
    failLinkAt = 1;
    check(!initiator->editRelation("add_dependency", b) && !links()[a].dependsOn.contains(b),
          "unpublished link reached disk");
    failLinkAt = 2;
    check(!initiator->editRelation("add_dependency", b), "fault not triggered");
    const auto recovered = links();
    workspace.refresh();
    check(recovered[a].dependsOn.contains(b) && recovered[b].blocks.contains(a), "recovery did not complete both endpoints");
    for (int attempt = 0; attempt < 2; ++attempt)
        check(initiator->editRelation("add_dependency", b), "recovery retry");
    check(initiator->replay(false) && !links()[a].dependsOn.contains(b) && !links()[b].blocks.contains(a), "inverse link");
    check(initiator->replay(false) && Project::load(root.absolutePath()).find(a)->status == "backlog", "duplicate recovery command");
    check(initiator->replay(true) && initiator->replay(true) && links()[a].dependsOn.contains(b), "redo link");
    check(initiator->editRelation("parent", b) && initiator->replay(false) && links()[a].parents.isEmpty(), "parent undo");
    check(initiator->replay(true) && links()[b].children.contains(a), "parent redo");
    check(initiator->editRelation("parent", "OS-012"), "parent change");
    const auto oldParent = root.filePath("ergasis/" + b + ".yaml");
    replace(oldParent, ("id: " + b + "\ncaption: Replacement\nstatus: backlog\n").toUtf8());
    check(!initiator->replay(false) && links()[a].parents == QStringList{"OS-012"}, "undo retargeted a replacement");
    qInfo("PASS session, legacy, planning, mirrored links and journal recovery");
}

#include "board_scroll.hpp"
#include "board_planning.hpp"
#include "board_planning_edges.hpp"
#include "workspace_shell.hpp"
#include "workspace_headers.hpp"
#include "workspace_changes_table.hpp"
#include "workspace_table_read.hpp"

void testProjectUnread(QGuiApplication &app);
void testProjectMarkRead(QGuiApplication &app);
void testProjectRemove(QGuiApplication &app);
void testProjectRemoveFault(const QString &root, bool restart);
void testLocalUnread();

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        if (args.value(1) == "--project-remove-fault") {
            testProjectRemoveFault(args.value(2), args.value(3) == "restart");
            return 0;
        }
        if (args.value(1) == "--project-remove") {
            testProjectRemove(app);
            return 0;
        }
        if (args.value(1) == "--project-unread") {
            testProjectUnread(app);
            testProjectMarkRead(app);
            testProjectRemove(app);
            testLocalUnread();
            return 0;
        }
        const bool boardRead = args.value(3) == "--board-read" || args.value(3) == "--board-restart";
        const bool tableRead = args.value(3) == "--table-read" || args.value(3) == "--table-restart";
        const bool boardPlanning = args.value(3).startsWith("--board-planning");
        const bool gallery = args.value(3).startsWith("--gallery");
        const bool changesTable = args.value(3) == "--workspace-changes-table";
        // Exercise keyboard navigation independently of the Mac user's text-fields-only setting.
        if (changesTable || boardRead || tableRead || boardPlanning || gallery || args.value(3) == "--links-preview" || args.value(3) == "--workspace-shell" || args.value(3) == "--workspace-headers")
            app.styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls);
        check(args.size() == 3 || (args.size() == 4
            && (changesTable || boardRead || tableRead || boardPlanning || gallery || args[3] == "--model-only" || args[3] == "--model-restart" || args[3] == "--diff-preview" || args[3] == "--properties-preview"
                || args[3] == "--links-preview" || args[3] == "--review-preview" || args[3] == "--board-scroll" || args[3] == "--board-scroll-edges" || args[3] == "--board-planning" || args[3] == "--workspace-shell" || args[3] == "--workspace-headers")), "test usage");
        const QDir root(args[1]);
        const QDir shots(args[2]);
        if (boardRead || tableRead) {
            QCoreApplication::setOrganizationName("TaxisTest");
            QCoreApplication::setApplicationName(tableRead ? "TableRead" : "BoardRead");
            QSettings::setDefaultFormat(QSettings::IniFormat);
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("../settings"));
        }
        if (boardPlanning) {
            QCoreApplication::setOrganizationName("TaxisTest");
            QCoreApplication::setApplicationName("BoardPlanning");
            QSettings::setDefaultFormat(QSettings::IniFormat);
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root.filePath("settings"));
        }
        Workspace workspace(boardRead || tableRead || boardPlanning);
        check(workspace.openProject(QUrl::fromLocalFile(root.absolutePath())), "opening legacy index");
        if (args.value(3).startsWith("--model-")) {
            testSession(workspace, root, args[3] == "--model-restart");
            return 0;
        }
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &workspace);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        check(!engine.rootObjects().isEmpty(), "can't load production QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
        check(window, "no production window");
        if (changesTable) {
            testWorkspaceChangesTable(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--board-planning") {
            testPlanningHorizontal(window);
            testBoardPlanning(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--board-planning-empty") {
            testBoardPlanningEmpty(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--board-planning-scroll") {
            testBoardPlanningScroll(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--board-scroll-edges") {
            testImmediateScrollAndEmptyLanes(window, workspace, root);
            return 0;
        }
        if (args.value(3) == "--board-scroll") {
            testBoardScroll(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--workspace-headers") {
            testWorkspaceHeaders(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--workspace-shell") {
            testWorkspaceShell(window, shots);
            return 0;
        }
        if (tableRead) {
            testWorkspaceTableRead(window, workspace, root, shots, args[3] == "--table-restart");
            return 0;
        }
        if (boardRead) {
            testBoardRead(window, workspace, root, shots, args[3] == "--board-restart");
            return 0;
        }
        if (gallery) {
            testGallery(window, workspace, root, shots, args[3]);
            return 0;
        }
        if (args.value(3) == "--links-preview") {
            testBoardLinks(window, workspace, root, shots);
            return 0;
        }
        if (args.value(3) == "--properties-preview") {
            captureTaskProperties(window, shots);
            return 0;
        }
        if (args.size() == 4) {
            captureDiffPreview(window, workspace, root, shots, args[3] == "--review-preview");
            return 0;
        }
        const auto oldSnapshot = contents(root.filePath("ergasis.yaml"));
        const auto oldYaml = contents(root.filePath("ergasis/TX-001.yaml"));
        check(window->title() == "Ergasis", "window title is not English");
        auto *scene = window->contentItem();
        check(QTest::qWaitForWindowExposed(window), "Ergasis window was not exposed");
        QTest::qWait(300);
        check(needItem(scene, "boardButton")->property("text").toString() == "Board"
              && needItem(scene, "tableButton")->property("text").toString() == "Table"
              && !item(scene, "timelineButton"),
              "view switcher is not English");
        auto *projectPicker = window->findChild<QObject *>("projectPicker");
        check(projectPicker && projectPicker->property("title").toString() == "Open project folder"
              && projectPicker->property("rejectLabel").toString() == "Cancel", "folder picker is not English");
        if (QGuiApplication::platformName() == "offscreen") {
            press(needItem(scene, "addProject"));
            check(projectPicker->property("visible").toBool(), "Add project did not open folder picker");
            check(QMetaObject::invokeMethod(projectPicker, "reject"), "could not cancel folder picker");
        }
        check(item(scene, "boardTask-TX-001") && item(scene, "boardTask-OS-005"), "old tasks not rendered in board");
        const auto fontOf = [](const QQuickItem *label) { return label->property("font").value<QFont>(); };
        check(QFontInfo(fontOf(needItem(scene, "boardHeading"))).family() == "JetBrains Mono",
              "board heading did not resolve to the bundled mono font");
        check(window->grabWindow().save(shots.filePath("board.png")), "board capture");
        auto *brand = needItem(scene, "brandButton");
        auto *logo = brand->property("contentItem").value<QQuickItem *>();
        check(logo && logo->mapToScene(QPointF()) == QPointF(55, 12)
              && logo->property("paintedWidth").toReal() == 138
              && logo->property("paintedHeight").toReal() == 38, "Ergasis logo did not load at 138 x 38");
        act(window, "showTask", "TX-001");
        auto *splitCard = needItem(scene, "card-TX-001");
        for (const auto [width, pane] : {std::pair{1024, 820}, std::pair{1360, 666}}) {
            window->resize(width, 850);
            QTest::qWait(180);
            check(splitCard->x() == width - pane && splitCard->width() == pane && splitCard->y() == 0 && splitCard->height() == scene->height(), "D050 drawer geometry");
            check(window->grabWindow().save(shots.filePath(QString("split-%1.png").arg(width))), "split capture");
        }
        auto *closeTask = needItem(splitCard, "closeTask");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          closeTask->mapToScene(closeTask->boundingRect().center()).toPoint());
        check(QTest::qWaitFor([&] { return !item(scene, "card-TX-001"); }),
              "clicking the close icon did not close the card");
        press(needItem(scene, "tableButton"));
        window->grabWindow();
        check(QTest::qWaitFor([&] {
            return item(scene, "tableTask-TX-001") && item(scene, "tableTask-OS-005");
        }, 2000), "legacy tasks not rendered in table");
        check(window->grabWindow().save(shots.filePath("table.png")), "table capture");
        auto *search = needItem(scene, "search");
        search->setProperty("text", "Онбординг");
        QTest::qWait(130);
        check(!item(scene, "tableTask-TX-001") && item(scene, "tableTask-OS-005"), "search filter");
        search->setProperty("text", "подсказки для пустой доски");
        QTest::qWait(130);
        check(!item(scene, "tableTask-TX-001") && item(scene, "tableTask-OS-005"), "description search");
        search->setProperty("text", "правки заголовка");
        QTest::qWait(130);
        check(!item(scene, "tableTask-TX-001"), "search included review history");
        search->setProperty("text", "");
        check(item(scene, "tableTask-TX-001") && item(scene, "tableTask-OS-005"), "dated/undated tasks absent from table");
        check(!item(scene, "timelineButton"), "Timeline remains navigable");
        window->setProperty("dueFilter", 2);
        check(QTest::qWaitFor([&] { return item(scene, "tableTask-TX-001") != nullptr; }), "undated task filtered out");
        window->setProperty("dueFilter", 0);
        press(needItem(scene, "sortDue"));
        check(!window->property("dueAscending").toBool(), "Due direction did not toggle");
        check(window->grabWindow().save(shots.filePath("due-table.png")), "Due table capture");
        press(needItem(scene, "tableTask-TX-001"));
        auto *oldCard = needItem(scene, "card-TX-001");
        check(oldCard->isVisible() && oldCard->property("ready").toBool(), "old card not loaded");
        check(needItem(oldCard, "taskType")->property("text").toString().isEmpty(), "legacy card acquired a type");
        check(contents(root.filePath("ergasis/TX-001.yaml")) == oldYaml, "read-only open rewrote original YAML");
        act(window, "pin", "TX-001");
        check(oldCard->property("pinned").toBool(), "card didn't enter tab");
        press(needItem(oldCard, "hideTask"));
        check(window->property("activeId").toString().isEmpty() && oldCard->property("pinned").toBool(),
              "brand button did not return to the project while keeping the tab");
        act(window, "selectTab", "TX-001");
        act(window, "showTask", "OS-005");
        auto *reviewCard = needItem(scene, "card-OS-005");
        check(reviewCard->isVisible() && !oldCard->isVisible() && !reviewCard->property("pinned").toBool(),
              "ordinary task opened from pinned context must not pin itself");
        act(window, "pin", "OS-005");

        auto *controller = reviewCard->property("controller").value<CardController *>();
        check(controller, "missing card controller");
        auto card = controller->card();
        const auto firstComment = card["comments"].toList().first().toMap();
        check(card["status"].toString() == "In Review" && firstComment["actor"].toString() == "Owner"
              && firstComment["body"].toString().startsWith("Нужно объяснить"),
              "task status or actor label was not translated, or comment content changed");
        reviewCard->setProperty("section", 0);
        auto *dueDateButton = needItem(reviewCard, "dueDateButton");
        check(dueDateButton->property("text").toString() == "18.12.2026", "due date missing full numeric year");
        check(QTest::qWaitFor([&] { return dueDateButton->isVisible(); }, 1000), "due date is hidden in task details");
        press(dueDateButton);
        check(needItem(scene, "calendarMonth")->property("text").toString() == "December 2026", "calendar month is not English");
        check(window->grabWindow().save(shots.filePath("calendar.png")), "calendar capture");
        window->requestActivate();
        check(QTest::qWaitFor([&] {
            return window->activeFocusItem() && window->activeFocusItem()->objectName() == "calendarBody";
        }, 1500), "calendar did not receive keyboard focus");
        QTest::keyClick(window, Qt::Key_Escape);
        const auto *datePopup = reviewCard->findChild<QObject *>("datePopup");
        check(datePopup && QTest::qWaitFor([&] { return !datePopup->property("visible").toBool(); }, 1000),
              "Escape did not close the calendar");
        auto attachments = card["attachments"].toList();
        check(attachments.size() == 2, "legacy attachment paths missing");
        const auto imagePath = attachments[0].toMap()["path"].toString();
        const auto imageUrl = controller->attachmentUrl(imagePath);
        check(imageUrl.isLocalFile() && !QImage(imageUrl.toLocalFile()).isNull(), "old image failed to open");
        const auto resultRelative = attachments[1].toMap()["path"].toString();
        const auto resultUrl = controller->attachmentUrl(resultRelative);
        const auto resultBytes = contents(resultUrl.toLocalFile());
        check(resultBytes.contains("Результат"), "old non-image attachment failed to open");
        check(controller->attachmentUrl("../ergasis.yaml").isEmpty(), "out-of-root attachment was accepted");
        auto *description = needItem(reviewCard, "description");
        auto *doc = description->property("textDocument").value<QQuickTextDocument *>()->textDocument();
        check(doc->toMarkdown().contains(imagePath), "legacy inline reference was lost");
        const auto legacyImage = doc->resource(QTextDocument::ImageResource, QUrl(imagePath));
        check(legacyImage.canConvert<QImage>() && !legacyImage.value<QImage>().isNull(), "legacy inline PNG was not loaded");
        reviewCard->setProperty("section", 0);
        QTest::qWait(100);
        const auto *typeLabel = needItem(reviewCard, "taskType");
        check(typeLabel->isVisible() && typeLabel->property("text").toString() == "Feature", "task type is missing");
        check(needItem(reviewCard, "cardIndex")->property("text").toString().endsWith("feature / OS-005"), "typed header");
        check(window->grabWindow().save(shots.filePath("card.png")), "card capture");
        press(needItem(reviewCard, "editMetadata"));
        auto *tagsInput = needItem(scene, "metadataTags");
        auto *saveProperties = needItem(scene, "doneMetadata");
        check(needItem(scene, "metadataType-feature")->property("selected").toBool(), "properties did not load the saved type");
        press(needItem(scene, "metadataType-bug"));
        press(needItem(scene, "removeMetadataTag-1"));
        tagsInput->setProperty("text", "CLI");
        press(needItem(scene, "addMetadataTag"));
        check(tagsInput->property("text").toString().isEmpty() && saveProperties->isEnabled(),
              "adding a tag did not clear the input or enable Save");
        check(window->grabWindow().save(shots.filePath("task-properties.png")), "task properties capture");
        const auto revision = controller->card().value("revision").toString();
        check(!controller->editMetadata("", {}, {}, revision), "model accepted a task without a type");
        check(!controller->editMetadata("bug", {"cli"}, {}, "stale"), "model accepted a stale properties edit");
        press(saveProperties);
        const auto classified = Project::load(root.absolutePath());
        const auto *savedTask = classified.find("OS-005");
        check(savedTask && value(savedTask->data["type"]) == "bug" && savedTask->tags == QStringList{"Интерфейс", "CLI"}
              && typeLabel->property("text").toString() == "Bug", "type and tags did not save together");
        const auto caption = needItem(reviewCard, "caption")->property("text");
        check(QFontInfo(fontOf(needItem(reviewCard, "caption"))).family() == "Golos Text",
              "task title did not resolve to the bundled body font");
        needItem(reviewCard, "caption")->setProperty("text", "Черновик намеренно сохранён");
        act(window, "selectTab", "TX-001");
        act(window, "selectTab", "OS-005");
        check(needItem(reviewCard, "caption")->property("text").toString() == "Черновик намеренно сохранён", "switching tabs lost draft");

        check(Project::load(root.absolutePath()).find("OS-005")->caption == "Черновик намеренно сохранён", "tab switch did not flush");
        press(needItem(reviewCard, "undoCard"));
        check(Project::load(root.absolutePath()).find("OS-005")->caption == caption.toString(), "undo did not persist");
        press(needItem(reviewCard, "redoCard"));
        check(Project::load(root.absolutePath()).find("OS-005")->caption == "Черновик намеренно сохранён", "redo did not persist");
        needItem(reviewCard, "caption")->setProperty("text", "Локальная версия");
        const auto cli = [&](QStringList arguments) {
            QProcess process;
            process.start(qEnvironmentVariable("ERGASIS_TEST_CLI"), QStringList{"--project", root.absolutePath()} + arguments);
            check(process.waitForFinished(8000) && process.exitCode() == 0, process.readAllStandardError().constData());
        };
        const auto legacyFile = root.filePath("ergasis/OS-005.yaml");
        auto external = Project::load(root.absolutePath());
        auto editingTask = external.find("OS-005");
        auto editedExternally = YAML::Clone(editingTask->data);
        editedExternally["caption"] = "Новый заголовок с диска";
        external.save(*editingTask, editedExternally);
        const auto remote = contents(legacyFile);
        check(QTest::qWaitFor([&] {
            for (const auto &entry : workspace.tasks()) {
                const auto task = entry.toMap();
                if (task.value("id") == "OS-005")
                    return task.value("caption") == "Новый заголовок с диска" && task.value("unread").toBool();
            }
            return false;
        }, 3000), "external write did not update the board and unread marker automatically");
        check(needItem(reviewCard, "caption")->property("text").toString() == "Локальная версия", "watcher lost draft");
        QTest::qWait(650);
        check(contents(legacyFile) == remote, "stale draft overwrote external YAML");
        check(needItem(reviewCard, "resolveCaptionDisk")->isVisible(), "title conflict cannot be resolved in the card");
        press(needItem(reviewCard, "resolveCaptionDisk"));
        check(needItem(reviewCard, "caption")->property("text").toString() == "Новый заголовок с диска", "current title was not loaded");
        needItem(reviewCard, "caption")->setProperty("text", "Мой заголовок");
        external = Project::load(root.absolutePath());
        editingTask = external.find("OS-005");
        editedExternally = YAML::Clone(editingTask->data);
        cli({"update", "OS-005", "--caption", "Вторая правка с диска"});
        workspace.refresh();
        QTest::qWait(650);
        external = Project::load(root.absolutePath());
        editingTask = external.find("OS-005");
        editedExternally = YAML::Clone(editingTask->data);
        editedExternally["caption"] = "Третья правка с диска";
        external.save(*editingTask, editedExternally);
        workspace.refresh();
        press(needItem(reviewCard, "resolveCaptionDraft"));
        external = Project::load(root.absolutePath());
        check(external.find("OS-005")->caption == "Третья правка с диска", "conflict resolution overwrote a newer title");
        check(needItem(reviewCard, "caption")->property("text").toString() == "Мой заголовок", "new conflict lost the title draft");
        press(needItem(reviewCard, "resolveCaptionDraft"));
        external = Project::load(root.absolutePath());
        check(external.find("OS-005")->caption == "Мой заголовок", "reconfirmed title draft was not saved");
        check(controller->replay(false) && Project::load(root.absolutePath()).find("OS-005")->caption == "Третья правка с диска",
              "undo did not restore real pre-write value");
        check(controller->replay(true), "could not redo accepted local value");
        needItem(reviewCard, "caption")->setProperty("text", caption);
        cli({"comment", "OS-005", "--body", "Параллельный комментарий", "--actor", "ИИ"});
        workspace.refresh();
        QTest::qWait(650);
        external = Project::load(root.absolutePath());
        check(external.find("OS-005")->caption == caption.toString() && external.find("OS-005")->data["comments"].size() == 3,
              "independent external update was not preserved");
        QTest::qWait(150);
        auto cursor = QTextCursor(doc);
        cursor.movePosition(QTextCursor::End);
        cursor.insertBlock();
        cursor.insertText("Сохранено в Qt Quick.");
        QTest::qWait(120);
        check(reviewCard->property("cardDirty").toBool(), "rich edit did not mark card dirty");
        QTest::qWait(650);
        const auto edited = Project::load(root.absolutePath());
        const auto *editedTask = edited.find("OS-005");
        check(editedTask && editedTask->description.contains("Сохранено в Qt Quick.")
              && editedTask->description.contains(imagePath)
              && editedTask->due == QDate(2026, 12, 18), "legacy card save lost edit, link or date");
        check(QMetaObject::invokeMethod(reviewCard, "showReview"), "review tab failed");
        QTest::qWait(130);
        auto *approve = needItem(reviewCard, "approveReview");
        check(approve->isEnabled() && approve->property("text").toString() == "Approve round 2",
              "valid legacy review is disabled or not English");
        const auto *approveText = approve->property("contentItem").value<QQuickItem *>();
        check(approveText && fontOf(approveText).weight() == QFont::DemiBold
              && QFontInfo(fontOf(approveText)).family() == "Golos Text",
              "review action did not use Golos Text at weight 600");
        check(window->grabWindow().save(shots.filePath("review.png")), "review capture");
        replace(resultUrl.toLocalFile(), resultBytes + "\nизменено");
        workspace.refresh();
        QTest::qWait(130);
        const auto currentRound = [](CardController *source) {
            return source->card().value("rounds").toList().front().toMap().value("number").toString();
        };
        const auto round = currentRound(controller);
        check(!approve->isEnabled() && !controller->decide(round, true, {}), "review accepted changed result");
        controller->openReviewFile(round, resultRelative);
        check(controller->message().contains(resultRelative), "opening changed result did not report the file");
        replace(resultUrl.toLocalFile(), resultBytes);
        workspace.refresh();
        QTest::qWait(130);
        check(approve->isEnabled(), "restored result couldn't be accepted");
        const auto validCard = contents(legacyFile);
        const auto project = Project::load(root.absolutePath());
        const auto *reviewTask = project.find("OS-005");
        auto data = YAML::Clone(reviewTask->data);
        auto rounds = data["reviews"];
        const auto older = rounds.size() - 1;
        const auto committedManifest = YAML::Clone(rounds[older]);
        auto legacyManifest = YAML::Clone(committedManifest);
        legacyManifest["commit"] = "unavailable historical commit";
        check(project.checkReview(legacyManifest, resultRelative) == resultUrl.toLocalFile(),
              "commit metadata prevented opening verified worktree result");
        const auto secondVerified = root.filePath("ergasis/OS-005/second-verified.txt");
        replace(secondVerified, "original");
        legacyManifest["files"]["ergasis/OS-005/second-verified.txt"] = hash("original").toStdString();
        check(project.checkReview(legacyManifest, resultRelative) == resultUrl.toLocalFile(), "two-file manifest was rejected");
        replace(secondVerified, "changed");
        bool rejectedUnopenedFile = false;
        try {
            project.checkReview(legacyManifest, resultRelative);
        } catch (const std::exception &error) {
            rejectedUnopenedFile = QString::fromUtf8(error.what()).contains("second-verified.txt");
        }
        check(rejectedUnopenedFile, "opening one result skipped verification of another result");
        check(QFile::remove(resultUrl.toLocalFile()), "couldn't simulate missing result");
        controller->openReviewFile(round, resultRelative);
        check(controller->message().contains(resultRelative), "opening missing result did not report the file");
        replace(resultUrl.toLocalFile(), resultBytes);
        auto next = YAML::Clone(rounds[older]);
        next["round"] = 3;
        rounds[older]["state"] = "superseded";
        rounds.push_back(next);
        needItem(reviewCard, "reviewNote")->setProperty("text", "Черновик предыдущего раунда");
        project.save(*reviewTask, data);
        workspace.refresh();
        QTest::qWait(130);
        check(!approve->isEnabled() && !controller->decide(round, true, {}), "stale round accepted");
        check(needItem(reviewCard, "reviewNote")->property("text").toString() == "Черновик предыдущего раунда",
              "stale round lost draft");
        press(needItem(reviewCard, "reloadReview"));
        check(currentRound(controller) == "3" && !controller->decide(round, true, {}), "old round accepted after reload");
        check(needItem(reviewCard, "reviewNote")->property("text").toString() == "Черновик предыдущего раунда",
              "reloading review lost draft");
        data["links"]["blocked_reason"] = "Нет доступа";
        auto fresh = Project::load(root.absolutePath());
        fresh.save(*fresh.find("OS-005"), data);
        workspace.refresh();
        press(needItem(reviewCard, "reloadReview"));
        check(!approve->isEnabled() && !controller->decide("3", true, {}), "accepted blocked task");
        check(controller->decide("3", false, "Есть препятствие"), "blocked task could not be returned");
        fresh = Project::load(root.absolutePath());
        check(fresh.visibleStatus(*fresh.find("OS-005")) == "blocked", "return discarded blocker");
        replace(legacyFile, validCard);
        needItem(reviewCard, "reviewNote")->setProperty("text", "");
        workspace.refresh();
        QTest::qWait(130);
        const auto commitOnly = YAML::Load("commit: abc");
        bool rejectedCommit = false;
        try {
            fresh.checkReview(commitOnly);
        } catch (const std::exception &error) {
            rejectedCommit = QString::fromUtf8(error.what()).contains("working tree");
        }
        check(rejectedCommit, "accepted commit-only manifest");
        needItem(reviewCard, "reviewNote")->setProperty("text", "Проверено после переноса");
        press(approve);
        const auto saved = Project::load(root.absolutePath());
        const auto *task = saved.find("OS-005");
        check(task && task->status == "completed", "review did not write status");
        check(value(task->data["reviews"][1]["note"]) == "Проверено после переноса", "review lost note");
        check(value(task->data["custom_legacy"]["keep"]) == "yes" && values(task->data["attachments"]).size() == 2,
              "review lost unknown fields or attachments");
        check(contents(root.filePath("ergasis.yaml")) == oldSnapshot && contents(root.filePath("ergasis/TX-001.yaml")) == oldYaml,
              "an unrelated file was rewritten");

        reviewCard->setProperty("section", 0);
        auto *editorDocument = description->property("textDocument").value<QQuickTextDocument *>();
        auto *clip = new QMimeData;
        clip->setHtml("<table><tr><th>First</th><th>Second</th></tr><tr><td>One</td><td>Two</td></tr></table>");
        QGuiApplication::clipboard()->setMimeData(clip);
        check(controller->paste(editorDocument, doc->characterCount() - 1), "could not insert clipboard table");
        QTextCursor rich(doc);
        rich.movePosition(QTextCursor::End);
        rich.insertBlock();
        const auto underlineStart = rich.position();
        rich.insertText("Подчёркивание", QTextCharFormat());
        check(controller->format(editorDocument, underlineStart, rich.position(), "underline"), "underlining failed");
        rich.insertBlock();
        rich.insertText("Две ширины ", QTextCharFormat());
        const auto imageStart = rich.position();
        QTextImageFormat unscaled;
        unscaled.setName(imagePath);
        rich.insertImage(unscaled);
        rich.insertText(" / ");
        const auto otherImage = rich.position();
        rich.insertImage(unscaled);
        check(controller->transformImage(editorDocument, imageStart, 120, 0), "first image size failed");
        check(controller->transformImage(editorDocument, otherImage, 240, 0), "second image size failed");
        rich.movePosition(QTextCursor::End);
        rich.insertBlock();
        rich.insertText("Проверить разметку");
        check(controller->format(editorDocument, rich.position(), rich.position(), "checklist"), "checklist failed");
        QTest::qWait(100);
        QTest::qWait(650);
        const auto richTask = Project::load(root.absolutePath());
        const auto markdown = richTask.find("OS-005")->description;
        check(markdown.contains("Подчёркивание") && markdown.contains("<u>") && markdown.contains("</u>") && markdown.contains("width=\"120\"")
              && markdown.contains("width=\"240\"") && markdown.contains("|") && markdown.contains("[ ]"),
              qPrintable("lost rich content after save: " + markdown));
        QList<int> imageWidths;
        bool reopenedUnderline = false;
        for (auto block = doc->begin(); block.isValid(); block = block.next())
            for (auto fragment = block.begin(); !fragment.atEnd(); ++fragment) {
                const auto part = fragment.fragment();
                const auto format = part.charFormat();
                if (format.isImageFormat())
                    imageWidths.append(qRound(format.toImageFormat().width()));
                if (part.text().contains("Подчёркивание"))
                    reopenedUnderline |= format.fontUnderline();
            }
        check(imageWidths.contains(120) && imageWidths.contains(240), "sized images did not reopen at 120 and 240 px");
        check(reopenedUnderline, "underline did not reopen with original formatting");
        const auto originalAttachments = values(richTask.find("OS-005")->data["attachments"]);
        check(controller->addImage(editorDocument, doc->characterCount() - 1, QUrl::fromLocalFile(root.filePath(imagePath))),
              "insert new image");
        QTest::qWait(650);
        const auto registered = [&] { return values(Project::load(root.absolutePath()).find("OS-005")->data["attachments"]); };
        const auto inserted = registered().last();
        const auto file = root.filePath(inserted);
        const auto bytes = contents(file);
        check(!originalAttachments.contains(inserted) && controller->replay(false) && contents(file) == bytes
              && registered() == originalAttachments, "image undo lost data or retained exclusive registration");
        replace(file, "changed");
        check(!controller->replay(true) && registered() == originalAttachments, "redo accepted modified image");
        replace(file, bytes);
        check(controller->replay(true) && registered().count(inserted) == 1 && contents(file) == bytes, "image redo failed");
        auto sharedProject = Project::load(root.absolutePath());
        const auto *neighbor = sharedProject.find("OS-001");
        auto sharedData = YAML::Clone(neighbor->data);
        sharedData["description"] = ("![Shared](" + inserted + ")").toStdString();
        sharedProject.save(*neighbor, sharedData);
        check(controller->replay(false) && registered().count(inserted) == 1 && contents(file) == bytes,
              "undo removed shared image registration");
        check(controller->replay(true) && registered().count(inserted) == 1, "redo duplicated shared registration");
        check(controller->replay(false), "restore original Markdown");
        check(controller->attachFile(QUrl::fromLocalFile(root.filePath("design/assets/taxis-symbol.svg"))),
              "could not link existing project file");
        auto attached = Project::load(root.absolutePath());
        check(values(attached.find("OS-005")->data["attachments"]).contains("design/assets/taxis-symbol.svg"),
              "project original was copied instead of linked");
        auto *composer = needItem(reviewCard, "commentEditor")->property("textDocument").value<QQuickTextDocument *>();
        auto comments = controller->card().value("comments").toList();
        check(comments[0].toMap()["owner"].toBool() && !comments[1].toMap()["ai"].toBool()
              && !comments[1].toMap()["owner"].toBool() && comments[2].toMap()["ai"].toBool(), "avatar mapping");
        check(comments[0].toMap()["time"].toString().contains(".2026"), "comment year missing");
        const auto originalRef = comments.first().toMap().value("reference").toString();
        composer->textDocument()->setPlainText("Ответ старому сообщению");
        check(controller->post(composer, originalRef), "reply to legacy message failed");
        comments = controller->card().value("comments").toList();
        const auto originalId = comments.first().toMap().value("id").toString();
        const auto reply = comments.last().toMap();
        check(!originalId.isEmpty() && reply.value("replyTo") == originalId, "broken legacy reply links");
        check(controller->loadComment(composer, reply.value("reference").toString()), "reply could not be edited");
        composer->textDocument()->setPlainText("Правка ответа");
        check(controller->post(composer, reply.value("reference").toString(), true), "editing reply failed");
        composer->textDocument()->clear(); // Done closes the existing-comment editor.
        check(controller->replay(false), "undo comment edit");
        check(controller->card()["comments"].toList().last().toMap()["body"].toString().contains("Ответ старому"), "undo lost original comment");
        check(controller->replay(true), "redo comment edit");
        const auto editedReply = controller->card().value("comments").toList().last().toMap();
        check(editedReply.value("id") == reply.value("id") && editedReply.value("replyTo") == originalId,
              "editing changed comment or reply IDs");

        auto *scroll = needItem(reviewCard, "cardScroll");
        scroll->setProperty("contentY", scroll->property("contentHeight").toReal() - scroll->height());
        QTest::qWait(150);
        check(window->grabWindow().save(shots.filePath("comments.png")), "comment capture");
        press(needItem(reviewCard, "editComment-" + reply.value("id").toString()));
        for (const auto &body : {"First update", "Second update"}) {
            QTextCursor input(composer->textDocument());
            input.select(QTextCursor::Document);
            input.insertText(body);
            QTest::qWait(650);
            const auto latest = Project::load(root.absolutePath());
            check(value(latest.find("OS-005")->data["comments"][3]["body"]).contains(body)
                  && composer->textDocument()->toPlainText().contains(body), "timed edit lost comment or composer");
        }
        press(needItem(reviewCard, "undoCard"));
        check(controller->card()["comments"].toList().last().toMap()["body"].toString().contains("First update"),
              "timed comment undo");
        act(window, "showTask", "OS-012");
        auto *minimal = needItem(scene, "card-OS-012");
        auto *minimalTitle = needItem(minimal, "caption");
        const auto minimalCaption = minimalTitle->property("text");
        minimalTitle->setProperty("text", "  ");
        act(window, "closeCard", "OS-012");
        check(minimal->property("failed").toBool() && minimalTitle->property("text") == "  ", "invalid input lost on close");
        QLockFile busy(root.filePath("ergasis/OS-012.yaml.lock"));
        check(busy.tryLock(), "test lock unavailable");
        minimalTitle->setProperty("text", "Waiting for lock");
        act(window, "closeCard", "OS-012");
        check(minimal->property("failed").toBool() && minimalTitle->property("text") == "Waiting for lock",
              "lock failure discarded draft");
        busy.unlock();
        minimalTitle->setProperty("text", "First burst");
        minimalTitle->setProperty("text", "Final burst");
        act(window, "closeCard", "OS-012");
        check(Project::load(root.absolutePath()).find("OS-012")->caption == "Final burst", "immediate close lost changes");
        act(window, "showTask", "OS-012");
        minimal = needItem(scene, "card-OS-012");
        press(needItem(minimal, "undoCard"));
        check(needItem(minimal, "caption")->property("text") == minimalCaption, "typing did not coalesce");
        minimal->setProperty("due", "2027-01-01");
        check(needItem(minimal, "dueDateButton")->property("text") == "01.01.2027", "calendar rollover");
        check(Project::load(root.absolutePath()).find("OS-012")->due == QDate(2027, 1, 1), "due not persisted immediately");
        check(!needItem(minimal, "redoCard")->isEnabled(), "redo invalidation");
        press(needItem(minimal, "undoCard"));
        check(!Project::load(root.absolutePath()).find("OS-012")->due.isValid(), "undo did not clear date");
        auto *captionInput = needItem(minimal, "caption");
        captionInput->forceActiveFocus();
        captionInput->setProperty("text", "Shortcut burst");
        QTest::keySequence(window, QKeySequence(QKeySequence::Undo));
        QTest::qWait(100);
        check(Project::load(root.absolutePath()).find("OS-012")->caption == minimalCaption.toString() && needItem(minimal, "redoCard")->isEnabled(), "shortcut undo");
        QTest::keySequence(window, QKeySequence(QKeySequence::Redo));
        QTest::qWait(100);
        check(Project::load(root.absolutePath()).find("OS-012")->caption == "Shortcut burst", "shortcut redo");
        press(needItem(minimal, "undoCard"));
        check(minimal->property("ready").toBool(), "minimal old task failed to load");
        const auto minimalData = minimal->property("controller").value<CardController *>()->card();
        check(minimalData["attachments"].toList().isEmpty() && minimalData["rounds"].toList().isEmpty(), "optional fields assumed required");
        auto snapshot = Project::load(root.absolutePath());
        const auto *minimalTask = snapshot.find("OS-012");
        auto changed = YAML::Clone(minimalTask->data);
        changed["description"] = "Уточнённое описание.";
        changed["attachments"].push_back(resultRelative.toStdString());
        changed["attachments"].push_back(imagePath.toStdString());
        const auto comment = YAML::Load("{actor: ИИ, body: Новый комментарий}");
        changed["comments"].push_back(comment);
        changed["comments"].push_back(YAML::Clone(comment));
        changed["comments"].push_back(YAML::Load("{actor: ИИ, body: Последний дайджест}"));
        snapshot.save(*minimalTask, changed);
        workspace.refresh();
        QTest::qWait(130);
        check(workspace.taskChanges("OS-012").size() == 6, "external changes lost comments or attachments");
        auto *parallelCard = workspace.openCard("OS-012");
        check(workspace.taskChanges("OS-012").size() == 6, "opening task cleared changes");
        workspace.closeCard(parallelCard);
        press(needItem(minimal, "showChanges"));
        check(workspace.taskChanges("OS-012").isEmpty(), "disclosed events were not cleared");
        check(minimal->property("disclosedChanges").toList().size() == 6, "displayed events disappeared");
        snapshot = Project::load(root.absolutePath());
        changed["comments"].push_back(YAML::Clone(comment));
        snapshot.save(*snapshot.find("OS-012"), changed);
        workspace.refresh();
        QTest::qWait(130);
        check(workspace.taskChanges("OS-012").size() == 1, "later comment was not counted separately");
        check(minimal->property("disclosedChanges").toList().size() == 6, "later comment changed disclosed set");
        press(needItem(minimal, "editMetadata"));
        auto *legacySave = needItem(scene, "doneMetadata");
        check(value(Project::load(root.absolutePath()).find("OS-012")->data["type"]).isEmpty(), "opening dialog assigned type");
        press(needItem(scene, "metadataType-task"));
        check(value(Project::load(root.absolutePath()).find("OS-012")->data["type"]) == "task", "type did not save immediately");
        check(window->grabWindow().save(shots.filePath("task-properties-no-tags.png")), "untagged properties capture");
        press(legacySave);
        const auto classifiedLegacy = Project::load(root.absolutePath());
        const auto *savedLegacy = classifiedLegacy.find("OS-012");
        check(savedLegacy && value(savedLegacy->data["type"]) == "task" && savedLegacy->tags.isEmpty(),
              "legacy card did not persist its new classification");
        QTemporaryDir secondProject;
        check(secondProject.isValid(), "could not create project fixture");
        const auto secondIndex = secondProject.filePath("ergasis.yaml");
        replace(secondIndex, "schema_version: 1\nproject: {name: Second, prefix: SP}\nnext_number: 1\ntasks: {}\n");
        const auto secondFolder = QUrl::fromLocalFile(secondProject.path());
        if (!window->property("shownId").toString().isEmpty())
            act(window, "closeCard", window->property("shownId"));
        act(window, "openProject", secondFolder);
        check(workspace.tasks().isEmpty(), "tasks leaked across project switch");
        press(brand);
        auto *empty = needItem(scene, "emptyBoardTitle");
        check(empty->isVisible() && empty->property("text") == "No tasks yet", "empty project guidance");
        check(window->grabWindow().save(shots.filePath("empty-board.png")), "empty board capture");
        auto *selected = needItem(scene, "project-Second");
        selected->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
        QTest::qWait(150);
        check(needItem(scene, "deleteProject-Second")->isEnabled(), "active project removal disabled");
        QTest::keyClick(window, Qt::Key_Escape);
        const auto emptyIndex = contents(secondIndex);
        check(QDir(secondProject.path()).mkdir("ergasis"), "empty fixture directory");
        replace(secondProject.filePath("ergasis/SP-001.yaml"), "id: SP-001\ncaption: First task\nstatus: backlog\n");
        replace(secondIndex, QByteArray(emptyIndex).replace("next_number: 1", "next_number: 2")
                .replace("tasks: {}", "tasks: {SP-001: ergasis/SP-001.yaml}"));
        check(QTest::qWaitFor([&] { return item(scene, "boardTask-SP-001"); }, 3500),
              "first external task did not appear on the empty board");
        replace(secondIndex, emptyIndex);
        check(workspace.openProject(QUrl::fromLocalFile(root.absolutePath())), "could not return to first project");
        check(!item(scene, "projectMenuButton") && !item(scene, "newTaskGuide") && !item(scene, "firstTaskGuide"),
              "obsolete board actions are still present");
        const auto secondData = contents(secondIndex);
        const auto contextMenu = [&] {
            QTest::qWait(250);
            auto *row = needItem(scene, "project-Second");
            QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier,
                              row->mapToScene(row->boundingRect().center()).toPoint());
            QTest::qWait(160);
            return needItem(scene, "deleteProject-Second");
        };
        check(contextMenu()->isEnabled() && workspace.current() == root.absolutePath(), "right click switched projects");
        check(window->grabWindow().save(shots.filePath("projects.png")), "project menu capture");
        QTest::keyClick(window, Qt::Key_Escape);
        check(QFile::remove(secondIndex), "could not simulate invalid project");
        check(!workspace.openProject(secondFolder) && workspace.current() == root.absolutePath()
              && workspace.message().contains(secondProject.path()), "failed project replaced the active board or omitted its path");
        replace(secondIndex, "schema_version: 1\nproject: {name: Second, prefix: SP}\nnext_number: 1\ntasks: {}\n");
        workspace.refresh();
        auto *removeProject = contextMenu();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          removeProject->mapToScene(removeProject->boundingRect().center()).toPoint());
        QTest::qWait(150);
        check(needItem(scene, "cancelProjectRemoval")->hasActiveFocus(), "Cancel not focused");
        QTest::keyClick(window, Qt::Key_Return); QTest::qWait(150);
        check(workspace.projects().size() == 2, "default Cancel removed project");
        removeProject = contextMenu();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, removeProject->mapToScene(removeProject->boundingRect().center()).toPoint());
        QTest::qWait(150);
        auto *confirmRemove = needItem(scene, "confirmProjectRemoval");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, confirmRemove->mapToScene(confirmRemove->boundingRect().center()).toPoint());
        QTest::qWait(150);
        check(contents(secondIndex) == secondData, "Remove changed project data");
        check(workspace.projects().size() == 1 && QFileInfo::exists(secondIndex), "disconnect modified project files");
        QTemporaryDir settingsRoot;
        check(settingsRoot.isValid(), "could not isolate settings");
        QCoreApplication::setOrganizationName("TaxisTest");
        QCoreApplication::setApplicationName("ErgasisSmoke");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsRoot.path());
        {
            Workspace remembered;
            check(remembered.openProject(QUrl::fromLocalFile(root.absolutePath()))
                  && remembered.openProject(secondFolder), "could not save project selection");
        }
        Workspace restored;
        check(restored.current() == QFileInfo(secondProject.path()).canonicalFilePath()
              && restored.projects().size() == 2, "project selection did not survive restart");
        exerciseMaintenance(window, shots);
        qInfo("PASS native mirrored links, cycle rejection, deletion refusal, confirmed ownership-safe deletion and journal recovery");
        qInfo("PASS split widths, project isolation, board/table/Due, search, old YAML and files, tabs, field merge, review, and change sets");
        return 0;
    } catch (const std::exception &error) {
        qCritical("FAIL %s", error.what());
        return 1;
    }
}
