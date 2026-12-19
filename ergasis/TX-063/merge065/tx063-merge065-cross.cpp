#include "workspace.hpp"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <stdexcept>

namespace {
void check(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}
void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "write fixture");
    check(file.write(bytes) == bytes.size(), "fixture bytes");
}
QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "read fixture");
    return file.readAll();
}
QString fixture(const QDir &root, const QString &name)
{
    check(root.mkpath(name + "/ergasis"), "create fixture");
    const QDir project(root.filePath(name));
    write(project.filePath("ergasis.yaml"), "schema_version: 1\nproject: {name: SameName, prefix: MX}\nnext_number: 4\ntasks:\n  MX-001: ergasis/MX-001.yaml\n  MX-002: ergasis/MX-002.yaml\n  MX-003: ergasis/MX-003.yaml\n");
    write(project.filePath("ergasis/MX-001.yaml"), "id: MX-001\ncaption: Drag source\nstatus: backlog\n");
    write(project.filePath("ergasis/MX-002.yaml"), "id: MX-002\ncaption: Planned target\nstatus: planned\n");
    write(project.filePath("ergasis/MX-003.yaml"), "id: MX-003\ncaption: Planning notice source\nstatus: backlog\n");
    return QFileInfo(project.absolutePath()).canonicalFilePath();
}
QQuickItem *find(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name) return item;
    for (auto *child : item->childItems())
        if (auto *match = find(child, name)) return match;
    return nullptr;
}
QQuickItem *need(QQuickItem *item, const QString &name)
{
    auto *match = find(item, name);
    check(match != nullptr, qPrintable("missing item " + name));
    return match;
}
QPoint center(QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width()/2, item->height()/2)).toPoint();
}
void click(QQuickWindow *window, QQuickItem *item)
{
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center(item));
    QTest::qWait(200);
}
void plan(Workspace &w, const QString &id)
{
    const auto p = Project::load(w.current());
    const auto *task = p.find(id);
    check(task && w.planBacklog(w.current(), id, QString::fromLatin1(task->revision)), "plan fixture task");
    check(w.planningMessage().contains("moved to Planned"), "missing planning notice");
}
QUrl url(const QString &path) { return QUrl::fromLocalFile(path); }
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    try {
        QTemporaryDir temp;
        check(temp.isValid(), "temporary root");
        const auto a = fixture(QDir(temp.path()), "A");
        const auto b = fixture(QDir(temp.path()), "B");
        const auto at = a + "/ergasis/MX-001.yaml";
        const auto bt = b + "/ergasis/MX-001.yaml";
        Workspace w(false);
        check(w.openProject(url(a)) && w.openProject(url(b)) && w.openProject(url(a)), "open fixture projects");
        write(a + "/ergasis/MX-002.yaml", read(a + "/ergasis/MX-002.yaml") + "description: External A\n");
        write(b + "/ergasis/MX-002.yaml", read(b + "/ergasis/MX-002.yaml") + "description: External B\n");
        w.refresh();
        const auto aUnread = w.taskChanges("MX-002");
        check(!aUnread.isEmpty() && w.totalUnreadCount() >= 2, "expected background and current unread");
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &w);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        check(!engine.rootObjects().isEmpty(), "load merged QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        check(window && QTest::qWaitForWindowExposed(window), "window exposed");
        window->resize(1440, 900);
        window->requestActivate();
        QTest::qWait(450);
        auto *scene = window->contentItem();
        const auto beforeA = read(at), beforeB = read(bt);
        auto *source = need(scene, "boardTask-MX-001");
        const auto start = center(source);
        const auto destination = center(need(scene, "boardLane-planned"));
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(window, start + QPoint(24, 0), 80);
        QTest::mouseMove(window, destination, 80);
        QTest::qWait(100);
        check(need(scene, "boardPlanningDrag")->property("dragging").toBool(), "drag did not start");
        check(w.openProject(url(b)), "switch to project with equal task IDs");
        QTest::qWait(220);
        check(!need(scene, "boardPlanningDrag")->property("dragging").toBool(), "cross-project ghost drag");
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, destination);
        QTest::qWait(180);
        check(read(at) == beforeA && read(bt) == beforeB && w.current() == b, "drag changed either same-ID task after project switch");
        const auto bUnread = w.taskChanges("MX-002");
        check(!bUnread.isEmpty(), "background unread lost on switch");
        plan(w, "MX-003");
        check(w.taskChanges("MX-002") == bUnread, "planning cleared existing unread");
        QTest::qWait(200);
        const auto pending = w.totalUnreadCount();
        w.markProjectChangesRead(url(a));
        check(w.taskChanges("MX-002") == bUnread && w.totalUnreadCount() < pending, "background mark affected selected project's unread");
        const auto entry = w.projects().at(1);
        check(entry.toMap().value("selected").toBool(), "remove fixture target selected");
        check(QMetaObject::invokeMethod(window, "requestRemove", Q_ARG(QVariant, entry)), "open active removal dialog");
        QTest::qWait(180);
        click(window, need(scene, "confirmProjectRemoval"));
        check(QTest::qWaitFor([&] { return w.current() == a; }, 1500), "active removal did not select fallback");
        check(w.projects().size() == 1 && w.planningMessage().isEmpty(), "active removal leaked old planning notice");
        check(!need(scene, "boardPlanningDrag")->property("dragging").toBool(), "active removal left ghost drag");
        check(read(at) == beforeA && read(bt) == beforeB, "active removal modified same-ID source files");
        qInfo("PASS combined same-ID project switch cancels held drag; project mark does not affect selected unread; active removal clears planning notice and preserves files");
        return 0;
    } catch (const std::exception &e) {
        qCritical("FAIL %s", e.what());
        return 1;
    }
}
