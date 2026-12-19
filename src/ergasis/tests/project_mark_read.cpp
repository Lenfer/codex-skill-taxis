#include "workspace.hpp"
#include "card.hpp"
#include "project_menu_test.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <stdexcept>

namespace {
using namespace ProjectMenuTest;
void check(bool value, const char *reason)
{
    if (!value) throw std::runtime_error(reason);
}
void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size(), "fixture write");
}
QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "fixture read");
    return file.readAll();
}
QString fixture(const QDir &root, const QString &name)
{
    check(root.mkpath(name + "/ergasis"), "fixture directory");
    const auto path = root.filePath(name);
    write(path + "/ergasis.yaml", "schema_version: 1\nproject: {name: Same, prefix: QA}\nnext_number: 3\ntasks: {QA-001: ergasis/QA-001.yaml, QA-002: ergasis/QA-002.yaml}\n");
    write(path + "/ergasis/QA-001.yaml", "id: QA-001\ncaption: Original\nstatus: backlog\ntype: task\n");
    write(path + "/ergasis/QA-002.yaml", "id: QA-002\ncaption: Completed\nstatus: completed\ntype: task\n");
    return QFileInfo(path).canonicalFilePath();
}
QByteArray checkpoint(const QString &path)
{
    QSettings settings;
    settings.sync();
    return settings.value("changeTracking/v1/" + QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex())).toByteArray();
}
QStringList ids(const QByteArray &bytes, const QString &task = "QA-001")
{
    QStringList result;
    for (const auto &event : QJsonDocument::fromJson(bytes).toVariant().toMap().value("unread").toMap().value(task).toList())
        result.append(event.toMap().value("id").toString());
    return result;
}
void counts(Workspace &w, int a, int b)
{
    const auto projects = w.projects();
    check(projects.size() == 2 && projects[0].toMap().value("unreadCount").toInt() == a
          && projects[1].toMap().value("unreadCount").toInt() == b && w.totalUnreadCount() == a + b, "mark project counts");
}
}

void testProjectMarkRead(QGuiApplication &app)
{
    Q_UNUSED(app);
    QTemporaryDir temp;
    QCoreApplication::setApplicationName("ProjectMarkRead-" + QFileInfo(temp.path()).fileName());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
    const auto a = fixture(QDir(temp.path()), "Taxis");
    const auto b = fixture(QDir(temp.path()), "SpaceTake");
    const auto af = a + "/ergasis/QA-001.yaml", bf = b + "/ergasis/QA-001.yaml", completed = b + "/ergasis/QA-002.yaml";
    const auto au = QUrl::fromLocalFile(a), bu = QUrl::fromLocalFile(b);
    {
        Workspace w;
        check(w.openProject(au) && w.openProject(bu) && w.openProject(au), "open two equal names");
        write(af, read(af).replace("Original", "Updated").replace("backlog", "planned") + "comments: [{id: C-1, body: Event}]\n");
        write(bf, read(bf).replace("Original", "Updated") + "comments: [{id: C-1, body: Event}]\n");
        write(completed, read(completed).replace("caption: Completed", "caption: Other"));
        w.refresh(); counts(w, 3, 2);
        const auto aBefore = checkpoint(a), bBefore = checkpoint(b), bYaml = read(bf);
        const auto bIds = ids(bBefore), completedIds = ids(bBefore, "QA-002");
        check(bIds.size() == 2 && completedIds.size() == 1, "fixture identities");
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, a + "/ergasis.yaml");
        w.markProjectChangesRead(bu);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
        counts(w, 3, 2);
        check(w.current() == a && w.message().contains("Try again") && checkpoint(a) == aBefore && checkpoint(b) == bBefore, "rollback identity/checkpoint");
        w.markProjectChangesRead(au); w.refresh(); counts(w, 0, 2);
        check(w.message().contains("Try again") && checkpoint(b) == bBefore, "other read cleared failure");
        write(bf, QByteArray(bYaml).replace("Event", "First edit")); w.refresh(); counts(w, 0, 3);
        const auto captured = ids(checkpoint(b));
        check(captured.mid(0, 2) == bIds && w.message().contains("Try again"), "captured event IDs or error lost");
        write(bf, read(bf).replace("First edit", "Second edit"));
        w.markProjectChangesRead(bu); counts(w, 0, 0);
        check(w.current() == a && w.message().isEmpty() && ids(checkpoint(b)).isEmpty()
              && ids(checkpoint(b), "QA-002") == completedIds, "retry scope/completed checkpoint");
        w.refresh(); counts(w, 0, 1);
        check(!captured.contains(ids(checkpoint(b)).value(0)), "uncaptured event identity lost");
        w.markProjectChangesRead(QUrl("https://example.test"));
        w.markProjectChangesRead(QUrl::fromLocalFile(temp.filePath("unknown"))); counts(w, 0, 1);
        write(completed, read(completed).replace("status: completed", "status: planned"));
        w.refresh(); counts(w, 0, 3);
    }
    {
        Workspace w;
        counts(w, 0, 3); check(w.current() == a, "restart selection/count");
        write(a + "/ergasis.yaml", read(a + "/ergasis.yaml").replace("name: Same", "name: Taxis"));
        write(b + "/ergasis.yaml", read(b + "/ergasis.yaml").replace("name: Same", "name: SpaceTake"));
        write(af, read(af).replace("Updated", "Later")); w.refresh(); counts(w, 1, 3);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &w);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        check(!engine.rootObjects().isEmpty(), "mark project production QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        check(window && QTest::qWaitForWindowExposed(window), "mark project window");
        window->resize(810, 550);
        auto *scene = window->contentItem();
        check(QMetaObject::invokeMethod(window, "showTask", Q_ARG(QVariant, QVariant("QA-001"))), "open pinned card");
        QTest::qWait(130); check(QMetaObject::invokeMethod(window, "pin", Q_ARG(QVariant, QVariant("QA-001"))), "explicit pin");
        check(QMetaObject::invokeMethod(window, "selectTab", Q_ARG(QVariant, QVariant("QA-001"))), "select pinned tab");
        QTest::qWait(150);
        auto *editor = need(need(scene, "card-QA-001"), "commentEditor");
        editor->forceActiveFocus(); editor->setProperty("text", "Private draft");
        const auto draftYaml = read(af);
        check(editor->hasActiveFocus(), "comment draft was not focused");
        check(editor->property("text").toString().contains("Private draft"), "draft fixture");
        const auto hide = [&] {
            check(QMetaObject::invokeMethod(window, "hideCard", Q_ARG(QVariant, QVariant("QA-001"))), "Hide pinned card");
            QTest::qWait(150);
            check(window->property("pinnedCount").toInt() == 1 && !window->property("modalDrawer").toBool(),
                  "Hide should preserve pin and expose projects");
        };
        const auto reopen = [&] {
            check(QMetaObject::invokeMethod(window, "selectTab", Q_ARG(QVariant, QVariant("QA-001"))), "reopen pinned tab");
            QTest::qWait(150);
            check(window->property("activeId") == "QA-001", "pinned tab selection");
        };
        for (const int width : {1360, 1024, 810}) {
            window->resize(width, 550); QTest::qWait(150);
            check(!need(scene, "sidebar")->isEnabled(), "modal bypassed sidebar guard");
            hide();
            check(openMenu(window, "SpaceTake")->isEnabled(), "project read after Hide");
            shot(window, "menu-" + QString::number(width)); QTest::keyClick(window, Qt::Key_Escape); QTest::qWait(150);
            reopen();
        }
        hide();
        auto *mark = openMenu(window, "SpaceTake"); shot(window, "background-enabled");
        check(mark->isEnabled() && need(scene, "deleteProject-SpaceTake")->isEnabled() && w.current() == a, "background menu availability/selection");
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, a + "/ergasis.yaml");
        click(window, mark);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
        counts(w, 1, 3);
        check(read(af) == draftYaml && editor->property("text").toString().contains("Private draft"), "focused unposted comment wrote YAML or lost draft");
        w.refresh(); QTest::qWait(150);
        shot(window, "pinned-error");
        check(need(scene, "projectReadError-SpaceTake")->isVisible() && window->property("pinnedCount").toInt() == 1, "hidden pinned error missing");
        mark = openMenu(window, "Taxis", true);
        check(mark->isEnabled() && need(scene, "deleteProject-Taxis")->isEnabled(), "current menu availability"); shot(window, "current-enabled");
        check(need(scene, "deleteProject-Taxis")->property("text").toString() == "Remove from list", "active Remove label");
        QTest::mouseMove(window, QPoint(window->width() - 5, window->height() - 5));
        QTest::keyClick(window, Qt::Key_Down); QTest::qWait(100); shot(window, "current-keyboard-focus");
        QTest::keyClick(window, Qt::Key_Return); QTest::qWait(150); counts(w, 0, 3);
        check(need(scene, "projectReadError-SpaceTake")->isVisible(), "other read cleared error");
        check(editor->property("text").toString().contains("Private draft"), "other read cleared draft");
        mark = openMenu(window, "Taxis"); check(!mark->isEnabled() && need(scene, "deleteProject-Taxis")->isEnabled(), "current zero menu"); shot(window, "current-zero");
        QTest::keyClick(window, Qt::Key_Escape); QTest::qWait(150);
        mark = openMenu(window, "SpaceTake", true, Qt::Key_Menu);
        QTest::keyClick(window, Qt::Key_Escape); QTest::qWait(150);
        check(need(scene, "project-SpaceTake")->hasActiveFocus(), "Escape did not restore row focus");
        mark = openMenu(window, "SpaceTake", true); click(window, mark); counts(w, 0, 0);
        check(w.current() == a && window->property("pinnedCount").toInt() == 1 && editor->property("text").toString().contains("Private draft")
              && !need(scene, "projectReadError-SpaceTake")->isVisible(), "success lost card, draft or error persisted");
        mark = openMenu(window, "SpaceTake"); check(!mark->isEnabled() && need(scene, "deleteProject-SpaceTake")->isEnabled(), "background zero menu"); shot(window, "background-zero");
        QTest::keyClick(window, Qt::Key_Escape);
        auto *card = need(scene, "card-QA-001");
        auto *caption = need(card, "caption");
        reopen();
        caption->forceActiveFocus(); caption->setProperty("text", "Autosaved title");
        hide();
        mark = openMenu(window, "SpaceTake"); QTest::keyClick(window, Qt::Key_Escape); QTest::qWait(650);
        check(read(af).contains("Autosaved title"), "existing field autosave regressed");
        check(editor->property("text").toString().contains("Private draft"), "field autosave lost unposted draft"); counts(w, 0, 0);
        write(af, read(af).replace("Autosaved title", "Newest")); w.refresh(); counts(w, 1, 0);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, a + "/ergasis.yaml"); w.markProjectChangesRead(au);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path()); check(w.message().contains("Try again"), "zero case lacks failure");
        w.markChangesRead("QA-001", {w.taskChanges("QA-001").first().toMap().value("id").toString()}); counts(w, 0, 0);
        check(w.message().isEmpty(), "zero count retained read error");
        write(af, read(af).replace("Newest", "Disclosed title")); w.refresh(); QTest::qWait(150);
        reopen();
        check(QMetaObject::invokeMethod(card, "showChanges"), "disclose feed"); QTest::qWait(150);
        const auto disclosed = card->property("disclosedChanges").value<QJSValue>().toVariant();
        check(card->property("changesExpanded").toBool() && disclosed.toList().size() == 1, "disclosed event fixture");
        write(af, read(af).replace("Disclosed title", "Waiting title")); w.refresh(); QTest::qWait(150);
        auto *scroll = need(card, "cardScroll"); scroll->setProperty("contentY", 35.0); QTest::qWait(50);
        const auto scrollBefore = scroll->property("contentY").toDouble();
        hide();
        mark = openMenu(window, "Taxis"); click(window, mark); counts(w, 0, 0);
        reopen();
        check(card->property("disclosedChanges").value<QJSValue>().toVariant() == disclosed && card->property("changesExpanded").toBool()
              && card->property("section").toInt() == 0 && qAbs(scroll->property("contentY").toDouble() - scrollBefore) < 1.0, "mark changed disclosed history or section/scroll");
        for (const int view : {0, 1}) {
            check(QMetaObject::invokeMethod(window, "selectView", Q_ARG(QVariant, QVariant(view))), "select filtered view");
            auto *search = need(scene, "search"); search->setProperty("text", "No matching tasks");
            write(af, read(af) + "# external " + QByteArray::number(view) + "\n"); w.refresh(); QTest::qWait(150);
            counts(w, 1, 0); check(window->property("searching").toBool(), "search fixture");
            mark = openMenu(window, "Taxis"); click(window, mark); counts(w, 0, 0);
            check(window->property("viewIndex").toInt() == view && search->property("text") == "No matching tasks", "context read changed view/search");
        }
    }
    qInfo("PASS project mark: duplicate names/IDs, identity, failure/cutoff, completion, restart, pinned menu and draft");
}
