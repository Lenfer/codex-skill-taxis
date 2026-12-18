#include "workspace.hpp"
#include "dock_badge.hpp"
#include "card.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <stdexcept>
#ifdef Q_OS_MACOS
#include <objc/message.h>
#include <objc/runtime.h>
#endif

namespace {
void ensure(bool success, const char *reason)
{
    if (!success) throw std::runtime_error(reason);
}
void write(const QString &path, const QByteArray &text)
{
    QFile file(path);
    ensure(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(text) == text.size(), "fixture write");
}
QByteArray task(const QByteArray &status, int comments, const QByteArray &caption = "Initial")
{
    QByteArray result = "id: QA-001\ncaption: " + caption + "\ntype: task\nstatus: " + status + "\n";
    if (comments) result += "comments:\n";
    for (int i = 0; i < comments; ++i)
        result += "  - {id: C-" + QByteArray::number(i) + ", body: Comment " + QByteArray::number(i) + "}\n";
    return result;
}
QString fixture(const QDir &root, const QString &name)
{
    ensure(root.mkpath(name + "/ergasis"), "fixture mkdir");
    const auto path = root.filePath(name);
    write(path + "/ergasis.yaml", "schema_version: 1\nproject: {name: " + name.toUtf8() + ", prefix: QA}\nnext_number: 2\ntasks: {QA-001: ergasis/QA-001.yaml}\n");
    write(path + "/ergasis/QA-001.yaml", task("backlog", 0));
    return QFileInfo(path).canonicalFilePath();
}
void counts(Workspace &workspace, qint64 a, qint64 b)
{
    const auto rows = workspace.projects();
    ensure(rows.first().toMap().value("unreadCount").toLongLong() == a, "wrong first count");
    ensure(rows.last().toMap().value("unreadCount").toLongLong() == b, "wrong second count");
    ensure(workspace.totalUnreadCount() == a + b, "wrong sum");
}
QQuickItem *findItem(QQuickItem *parent, const QString &name)
{
    if (parent->objectName() == name) return parent;
    for (auto *child : parent->childItems())
        if (auto *found = findItem(child, name)) return found;
    return nullptr;
}
void checkBadge(QQuickWindow *window, const QString &name, qint64 count)
{
    auto *badge = findItem(window->contentItem(), "projectUnread-" + name);
    auto *row = findItem(window->contentItem(), "project-" + name);
    ensure(badge && row && badge->isVisible() == (count > 0), "sidebar badge visibility");
    if (!count) return;
    auto *digits = findItem(badge, "projectUnreadNumber");
    const auto bounds = badge->mapRectToItem(row, badge->boundingRect());
    ensure(digits && digits->property("text").toString() == QString::number(count), "sidebar badge text");
    ensure(bounds.left() >= -0.5 && bounds.top() >= -0.5 && bounds.right() < row->width(), "sidebar badge clipped");
    ensure(digits->width() <= badge->width() - 4, "sidebar badge text clipped");
    auto *progress = findItem(row, "projectProgressCount");
    ensure(progress && bounds.right() < progress->mapToItem(row, QPointF()).x(), "badge overlap with counters");
}
void nativeBadge(qint64 count)
{
#ifdef Q_OS_MACOS
    if (QGuiApplication::platformName() != "cocoa") return;
    const auto send = [](id target, const char *method) {
        return reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(target, sel_registerName(method));
    };
    const auto app = send(reinterpret_cast<id>(objc_getClass("NSApplication")), "sharedApplication");
    const auto tile = send(app, "dockTile");
    const auto label = send(tile, "badgeLabel");
    const auto bytes = label ? reinterpret_cast<const char *(*)(id, SEL)>(objc_msgSend)(label, sel_registerName("UTF8String")) : nullptr;
    ensure(QString::fromUtf8(bytes) == (count ? QString::number(count) : QString()), "native Dock badge mismatch");
#else
    Q_UNUSED(count);
#endif
}
}

void testProjectUnread(QGuiApplication &app)
{
    QTemporaryDir temp;
    ensure(temp.isValid(), "temp");
    QCoreApplication::setOrganizationName("TaxisTest");
    QCoreApplication::setApplicationName("ProjectUnread-" + QFileInfo(temp.path()).fileName());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
    QStandardPaths::setTestModeEnabled(true);
    const auto a = fixture(QDir(temp.path()), "Taxis");
    const auto b = fixture(QDir(temp.path()), "SpaceTake");
    const auto af = a + "/ergasis/QA-001.yaml";
    const auto bf = b + "/ergasis/QA-001.yaml";
    const auto transaction = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("transactions/"
        + QString::fromLatin1(QCryptographicHash::hash(b.toUtf8(), QCryptographicHash::Sha256).toHex()) + ".json");
    const auto connect = [&](Workspace &w) {
        ensure(w.openProject(QUrl::fromLocalFile(a)) && w.openProject(QUrl::fromLocalFile(b))
            && w.openProject(QUrl::fromLocalFile(a)), "open fixtures");
    };
    {
        Workspace w;
        bindDockBadge(app, w);
        connect(w);
        counts(w, 0, 0);
        write(af, task("planned", 2));
        write(bf, task("backlog", 2));
        ensure(QTest::qWaitFor([&]{ return w.totalUnreadCount() == 5; }, 3500), "watch capture");
        counts(w, 3, 2); nativeBadge(5);
        w.refresh(); counts(w, 3, 2);
        auto *card = qobject_cast<CardController *>(w.openCard("QA-001"));
        ensure(card && card->setBlockedReason("Own edit"), "local save");
        counts(w, 3, 2);
        w.closeCard(card);
        w.markProjectChangesRead(QUrl::fromLocalFile(b)); counts(w, 3, 0); nativeBadge(3);
        ensure(w.current() == a, "background read switched project");
        w.markBoardChangesRead(); counts(w, 0, 0); nativeBadge(0);
        write(af, task("planned", 4, "Second title"));
        write(bf, task("planned", 3));
        w.refresh(); counts(w, 3, 2);
        write(bf, task("planned", 4));
        ensure(QTest::qWaitFor([&]{ return w.totalUnreadCount() == 6; }, 3500), "background increment");
        counts(w, 3, 3); nativeBadge(6);
        w.markBoardChangesRead(); counts(w, 0, 3); nativeBadge(3);
        ensure(w.openProject(QUrl::fromLocalFile(b)), "switch");
        w.markBoardChangesRead(); counts(w, 0, 0); nativeBadge(0);
        ensure(w.openProject(QUrl::fromLocalFile(a)), "switch back");
    }
    {
        Workspace w;
        bindDockBadge(app, w);
        counts(w, 0, 0); nativeBadge(0);
        write(bf, task("planned", 5));
        w.refresh(); counts(w, 0, 1);
        write(bf, task("completed", 5));
        w.refresh(); counts(w, 0, 0);
        write(bf, task("planned", 5));
        w.refresh(); counts(w, 0, 3);
        write(transaction, "pending journal test");
        w.refresh(); counts(w, 0, 3);
        ensure(w.projects().last().toMap().contains("error") && QFile::exists(transaction), "background journal recovered");
        ensure(QFile::remove(transaction), "remove test journal");
        ensure(QTest::qWaitFor([&]{ return !w.projects().last().toMap().contains("error"); }, 3500), "retry without file edit");
        write(bf, "broken: [");
        w.refresh(); counts(w, 0, 3);
    }
    {
        Workspace w;
        bindDockBadge(app, w);
        counts(w, 0, 3); nativeBadge(3);
        ensure(w.current() == a && w.projects().last().toMap().contains("error"), "restart selection/error");
        write(bf, task("planned", 6));
        ensure(QTest::qWaitFor([&]{ return w.totalUnreadCount() == 4; }, 3500), "resume repaired source");
        QLockFile lock(transaction + ".lock");
        ensure(lock.tryLock(), "hold transient lock");
        write(bf, task("planned", 7));
        w.refresh(); counts(w, 0, 4);
        lock.unlock();
        ensure(QTest::qWaitFor([&]{ return w.totalUnreadCount() == 5; }, 3500), "retry after unlock");
        counts(w, 0, 5); nativeBadge(5);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &w);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        ensure(!engine.rootObjects().isEmpty(), "production QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        ensure(window && QTest::qWaitForWindowExposed(window), "window exposed");
        for (const auto count : {5, 9, 99, 9999}) {
            if (count != 5) {
                write(bf, task("planned", count + 2));
                w.refresh(); counts(w, 0, count);
            }
            for (const int width : {1440, 810}) {
                window->resize(width, 650);
                QTest::qWait(120);
                checkBadge(window, "SpaceTake", count);
                checkBadge(window, "Taxis", 0);
            }
        }
        ensure(lock.tryLock(), "hold source during mark");
        write(bf, task("planned", 10002)); w.refresh(); counts(w, 0, 9999);
        w.markProjectChangesRead(QUrl::fromLocalFile(b)); counts(w, 0, 0); nativeBadge(0);
        ensure(w.current() == a && w.projects().last().toMap().contains("error"), "unavailable source opened during mark");
        lock.unlock(); w.refresh(); counts(w, 0, 1);
        w.disconnectProject(QUrl::fromLocalFile(b));
        ensure(w.projects().size() == 1 && !w.totalUnreadCount() && QFile::exists(bf), "disconnect");
        nativeBadge(0);
    }
    qInfo("PASS project counts, native Dock, checkpoints, completion, background errors and retry");
}
