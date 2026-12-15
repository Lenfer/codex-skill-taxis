#include "card.hpp"
#include "workspace.hpp"
#include <QCryptographicHash>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>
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

void captureDiffPreview(QQuickWindow *window, Workspace &workspace, const QDir &root, const QDir &shots)
{
    const QString id = "СВ-24";
    const auto path = root.filePath("ergasis/" + id + ".yaml");
    const auto capture = [&](const QString &state, int width) {
        window->resize(width, 850);
        QTest::qWait(180);
        const auto frame = window->grabWindow();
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
    replace(index, indexed);
    replace(parent, "id: QA-001\ncaption: Родитель\nstatus: completed\nlinks: {subtasks: [QA-002]}\n"
                    "attachments: [ergasis/QA-001/private.txt, ergasis/QA-001/shared.txt]\n");
    replace(child, "id: QA-002\ncaption: Дочерняя\nstatus: backlog\n");
    replace(third, "id: QA-003\ncaption: Третья\nstatus: backlog\nreviews:\n"
                   "  - files: {ergasis/QA-001/shared.txt: placeholder}\n");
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
    press(needItem(card, "add_dependencySave"));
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
    auto plan = controller->prepareDeletion();
    check(!plan.value("token").toString().isEmpty() && plan.value("files").toStringList().size() == 2
          && plan.value("files").toStringList().contains("ergasis/QA-001/private.txt"),
          "preview failed to retain shared attachment");
    replace(privateFile, "updated since backup");
    check(!controller->confirmDeletion(plan.value("token").toString()) && contents(index) == indexed && QFile::exists(parent),
          "stale backup modified project");
    replace(privateFile, contents(backup.filePath("ergasis/QA-001/private.txt")));
    press(needItem(card, "taskActions"));
    QQuickItem *remove = needItem(scene, "requestDeleteTask");
    check(QMetaObject::invokeMethod(remove, "triggered"), "delete menu did not open confirmation");
    QTest::qWait(160);
    check(QFile::exists(parent), "opening confirmation deleted card");
    check(window->grabWindow().save(shots.filePath("delete-confirmation.png")), "delete confirmation capture");
    QTest::qWait(1050);
    press(needItem(scene, "confirmDeleteTask"));
    qputenv("PATH", oldPath);
    qunsetenv("ERGASIS_SMOKE_BACKUP");
    loaded = Project::load(root.absolutePath());
    check(!loaded.find("QA-001") && !QFile::exists(parent) && !QFile::exists(privateFile) && QFile::exists(shared),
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
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        check(args.size() == 3 || (args.size() == 4 && args[3] == "--diff-preview"), "test usage");
        const QDir root(args[1]);
        const QDir shots(args[2]);
        Workspace workspace(false);
        check(workspace.openProject(QUrl::fromLocalFile(root.absolutePath())), "opening legacy index");
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &workspace);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        check(!engine.rootObjects().isEmpty(), "can't load production QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().front());
        check(window, "no production window");
        if (args.size() == 4) {
            captureDiffPreview(window, workspace, root, shots);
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
              && needItem(scene, "timelineButton")->property("text").toString() == "Timeline",
              "view switcher is not English");
        const auto *projectPicker = window->findChild<QObject *>("projectPicker");
        check(projectPicker && projectPicker->property("title").toString() == "Open project folder"
              && projectPicker->property("rejectLabel").toString() == "Cancel", "folder picker is not English");
        check(item(scene, "boardTask-TX-001") && item(scene, "boardTask-OS-005"), "old tasks not rendered in board");
        const auto fontOf = [](const QQuickItem *label) { return label->property("font").value<QFont>(); };
        check(QFontInfo(fontOf(needItem(scene, "boardHeading"))).family() == "JetBrains Mono",
              "board heading did not resolve to the bundled mono font");
        check(window->grabWindow().save(shots.filePath("board.png")), "board capture");
        act(window, "showTask", "TX-001");
        auto *splitCard = needItem(scene, "card-TX-001");
        for (const auto [width, pane] : {std::pair{1024, 228}, std::pair{1360, 412}}) {
            window->resize(width, 850);
            QTest::qWait(180);
            check(splitCard->x() == pane && splitCard->width() == width - pane, "review drawer geometry");
            check(window->grabWindow().save(shots.filePath(QString("split-%1.png").arg(width))), "split capture");
        }
        act(window, "removeCard", "TX-001");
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
        press(needItem(scene, "timelineButton"));
        check(item(scene, "timelineTask-TX-001") && item(scene, "timelineTask-OS-005"), "dated and undated tasks not in timeline");
        check(window->grabWindow().save(shots.filePath("timeline.png")), "timeline capture");
        press(needItem(scene, "timelineTask-TX-001"));
        auto *oldCard = needItem(scene, "card-TX-001");
        check(oldCard->isVisible() && oldCard->property("ready").toBool(), "old card not loaded");
        check(needItem(oldCard, "taskType")->property("text").toString().isEmpty(), "legacy card acquired a type");
        check(contents(root.filePath("ergasis/TX-001.yaml")) == oldYaml, "read-only open rewrote original YAML");
        act(window, "pin", "TX-001");
        check(oldCard->property("pinned").toBool(), "card didn't enter tab");
        act(window, "showTask", "OS-005");
        auto *reviewCard = needItem(scene, "card-OS-005");
        check(reviewCard->isVisible() && !oldCard->isVisible(), "separate task tabs did not switch");

        auto *controller = reviewCard->property("controller").value<CardController *>();
        check(controller, "missing card controller");
        auto card = controller->card();
        const auto firstComment = card["comments"].toList().first().toMap();
        check(card["status"].toString() == "In Review" && firstComment["actor"].toString() == "Owner"
              && firstComment["body"].toString().startsWith("Нужно объяснить"),
              "task status or actor label was not translated, or comment content changed");
        reviewCard->setProperty("section", 0);
        auto *dueDateButton = needItem(reviewCard, "dueDateButton");
        check(dueDateButton->property("text").toString() == "18 December 2026", "due date is not English");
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
        check(window->grabWindow().save(shots.filePath("card.png")), "card capture");
        press(needItem(reviewCard, "editMetadata"));
        auto *tagsInput = needItem(scene, "metadataTags");
        auto *saveProperties = needItem(scene, "saveMetadata");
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
        check(needItem(reviewCard, "caption")->property("text").toString() == "Черновик намеренно сохранён", "watcher lost draft");
        press(needItem(reviewCard, "saveCard"));
        check(contents(legacyFile) == remote, "stale draft overwrote external YAML");
        check(needItem(reviewCard, "resolveCaptionDisk")->isVisible(), "title conflict cannot be resolved in the card");
        press(needItem(reviewCard, "resolveCaptionDisk"));
        check(needItem(reviewCard, "caption")->property("text").toString() == "Новый заголовок с диска", "current title was not loaded");
        needItem(reviewCard, "caption")->setProperty("text", "Мой заголовок");
        external = Project::load(root.absolutePath());
        editingTask = external.find("OS-005");
        editedExternally = YAML::Clone(editingTask->data);
        editedExternally["caption"] = "Вторая правка с диска";
        external.save(*editingTask, editedExternally);
        workspace.refresh();
        press(needItem(reviewCard, "saveCard"));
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
        needItem(reviewCard, "caption")->setProperty("text", caption);
        external = Project::load(root.absolutePath());
        editingTask = external.find("OS-005");
        editedExternally = YAML::Clone(editingTask->data);
        editedExternally["comments"].push_back(YAML::Load("{actor: ИИ, body: Параллельный комментарий}"));
        external.save(*editingTask, editedExternally);
        workspace.refresh();
        press(needItem(reviewCard, "saveCard"));
        external = Project::load(root.absolutePath());
        check(external.find("OS-005")->caption == caption.toString() && external.find("OS-005")->data["comments"].size() == 3,
              "independent external update was not preserved");
        QTest::qWait(150);
        auto cursor = QTextCursor(doc);
        cursor.movePosition(QTextCursor::End);
        cursor.insertBlock();
        cursor.insertText("Сохранено в Qt Quick.");
        QTest::qWait(120);
        auto *saveButton = needItem(reviewCard, "saveCard");
        check(saveButton->isEnabled(), "rich editor change did not enable Save");
        press(saveButton);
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
        press(needItem(reviewCard, "saveCard"));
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
        check(controller->attachFile(QUrl::fromLocalFile(root.filePath("design/assets/taxis-symbol.svg"))),
              "could not link existing project file");
        auto attached = Project::load(root.absolutePath());
        check(values(attached.find("OS-005")->data["attachments"]).contains("design/assets/taxis-symbol.svg"),
              "project original was copied instead of linked");
        auto *composer = needItem(reviewCard, "commentEditor")->property("textDocument").value<QQuickTextDocument *>();
        auto comments = controller->card().value("comments").toList();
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
        const auto editedReply = controller->card().value("comments").toList().last().toMap();
        check(editedReply.value("id") == reply.value("id") && editedReply.value("replyTo") == originalId,
              "editing changed comment or reply IDs");

        act(window, "showTask", "OS-012");
        auto *minimal = needItem(scene, "card-OS-012");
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
        auto *legacySave = needItem(scene, "saveMetadata");
        check(!legacySave->isEnabled(), "legacy properties allowed saving without a type");
        press(needItem(scene, "metadataType-task"));
        check(legacySave->isEnabled(), "a type alone did not enable Save");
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
        check(workspace.openProject(secondFolder) && workspace.tasks().isEmpty(), "tasks leaked across project switch");
        check(workspace.openProject(QUrl::fromLocalFile(root.absolutePath())), "could not return to first project");
        auto *projectMenuButton = needItem(scene, "projectMenuButton");
        press(projectMenuButton);
        check(QFontInfo(fontOf(needItem(scene, "projectsHeading"))).family() == "JetBrains Mono",
              "project menu heading did not resolve to the bundled mono font");
        check(window->grabWindow().save(shots.filePath("projects.png")), "project menu capture");
        press(projectMenuButton);
        check(QFile::remove(secondIndex), "could not simulate invalid project");
        check(!workspace.openProject(secondFolder) && workspace.current() == root.absolutePath()
              && workspace.message().contains(secondProject.path()), "failed project replaced the active board or omitted its path");
        replace(secondIndex, "schema_version: 1\nproject: {name: Second, prefix: SP}\nnext_number: 1\ntasks: {}\n");
        workspace.disconnectProject(secondFolder);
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
        qInfo("PASS split widths, project isolation, board/table/timeline, search, old YAML and files, tabs, field merge, review, and change sets");
        return 0;
    } catch (const std::exception &error) {
        qCritical("FAIL %s", error.what());
        return 1;
    }
}
