#include "workspace.hpp"
#include "card.hpp"
#include "project_menu_test.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJSValue>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QProcess>
#include <QProcessEnvironment>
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
    write(path + "/ergasis.yaml", QByteArray("schema_version: 1\nproject: {name: Same, prefix: QA}\nnext_number: 3\ntasks: {QA-001: ergasis/QA-001.yaml, QA-002: ergasis/QA-002.yaml}\n").replace("Same", name.toUtf8()));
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
}

void testProjectRemove(QGuiApplication &app)
{
    Q_UNUSED(app);
    QTemporaryDir temp;
    QStandardPaths::setTestModeEnabled(true);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QCoreApplication::setOrganizationName("TaxisTest");
    QCoreApplication::setApplicationName("ProjectRemove-" + QFileInfo(temp.path()).fileName());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temp.path());
    const auto a = fixture(QDir(temp.path()), "A");
    const auto b = fixture(QDir(temp.path()), "B");
    const auto c = fixture(QDir(temp.path()), "C");
    const auto au = QUrl::fromLocalFile(a), bu = QUrl::fromLocalFile(b), cu = QUrl::fromLocalFile(c);
    const auto af = a + "/ergasis/QA-001.yaml";
    const auto bf = b + "/ergasis/QA-001.yaml";
    const auto beforeB = read(bf);
    const auto recoveredB = QByteArray(beforeB).replace("Original", "Recovered");
    const auto journal = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("transactions/" + QString::fromLatin1(QCryptographicHash::hash(b.toUtf8(), QCryptographicHash::Sha256).toHex()) + ".json");
    check(QDir().mkpath(QFileInfo(journal).absolutePath()), "journal directory");
    const auto journalBytes = QJsonDocument(QJsonArray{QJsonObject{
        {"path", "ergasis/QA-001.yaml"},
        {"before", QString::fromLatin1(QCryptographicHash::hash(beforeB, QCryptographicHash::Sha256).toHex())},
        {"after", QString::fromLatin1(recoveredB.toBase64())}
    }}).toJson();
    {
        Workspace w;
        check(w.openProject(au) && w.openProject(bu) && w.openProject(cu) && w.openProject(au), "remove fixtures");
        const auto bytes = read(af);
        write(af, QByteArray(bytes).replace("Original", "Changed"));
        w.refresh();
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("workspace", &w);
        engine.load(QUrl("qrc:/ergasis/Main.qml"));
        check(!engine.rootObjects().isEmpty(), "remove production QML");
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        check(window && QTest::qWaitForWindowExposed(window), "remove window");
        window->resize(810, 550); window->requestActivate(); QTest::qWait(250);
        auto *scene = window->contentItem();
        check(QMetaObject::invokeMethod(window, "showTask", Q_ARG(QVariant, QVariant("QA-001"))), "open removal card");
        QTest::qWait(250);
        check(QMetaObject::invokeMethod(window, "pin", Q_ARG(QVariant, QVariant("QA-001"))), "pin removal card");
        QTest::qWait(150);
        auto *editor = need(need(scene, "card-QA-001"), "commentEditor");
        editor->setProperty("text", "Private draft");
        const auto open = [&] {
            if (window->property("modalDrawer").toBool()) {
                check(QMetaObject::invokeMethod(window, "hideCard", Q_ARG(QVariant, QVariant("QA-001"))), "Hide removal pin");
                QTest::qWait(150);
                check(!window->property("modalDrawer").toBool(), "modal must be dismissed before project action");
            }
            openMenu(window, "A", true);
            click(window, need(scene, "deleteProject-A"));
            QTest::qWait(150);
        };
        open();
        check(need(scene, "cancelProjectRemoval")->hasActiveFocus(), "default Cancel lost focus");
        QTest::keyClick(window, Qt::Key_Return); QTest::qWait(150);
        check(w.projects().size() == 3 && editor->property("text").toString().contains("Private draft"), "cancel removed project or draft");
        open(); click(window, need(scene, "confirmProjectRemoval")); QTest::qWait(200);
        shot(window, "remove-draft-confirmation");
        check(need(scene, "confirmProjectRemoval")->property("text").toString().contains("discard draft"), "missing draft confirmation");
        QTest::keyClick(window, Qt::Key_Escape); QTest::qWait(150);
        check(w.current() == a && editor->property("text").toString().contains("Private draft"), "second cancel lost draft");
        const auto otherCheckpoint = checkpoint(c);
        { QSettings probe; probe.sync(); check(probe.status() == QSettings::NoError, "clean fixture settings"); }
        write(journal, journalBytes);
        const auto directory = QFileInfo(QSettings().fileName()).absolutePath();
        const auto permissions = QFile::permissions(directory);
        const auto settingsSnapshot = [] {
            QVariantMap result;
            QSettings settings; settings.sync();
            for (const auto &key : settings.allKeys())
                result.insert(key, settings.value(key));
            return result;
        };
        const auto previous = settingsSnapshot();
        check(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "background fault permission");
        const bool backgroundFailed = !w.disconnectProject(cu);
        check(QFile::setPermissions(directory, permissions), "background permission restore");
        check(backgroundFailed && previous == settingsSnapshot() && w.current() == a && w.projects().size() == 3,
              "background same-backend failure rollback");
        open(); click(window, need(scene, "confirmProjectRemoval")); QTest::qWait(200);
        check(QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "active fault permission");
        click(window, need(scene, "confirmProjectRemoval")); QTest::qWait(200);
        check(QFile::setPermissions(directory, permissions), "active permission restore");
        check(w.current() == a && w.projects().size() == 3 && previous == settingsSnapshot()
              && editor->property("text").toString().contains("Private draft")
              && read(journal) == journalBytes && read(bf) == beforeB, "active consent failure rollback");
        check(need(scene, "projectRemoveError-A")->isVisible(), "pinned removal error hidden");
        shot(window, "remove-failure-draft-retained");
        // An error for another path must not reveal this project's equal task ID.
        window->setProperty("activeId", "");
        check(QMetaObject::invokeMethod(window, "revealFailedRemoval",
                  Q_ARG(QVariant, QVariant(bu)), Q_ARG(QVariant, QVariant("QA-001")))
              && window->property("activeId").toString().isEmpty(), "cross-project error navigation");
        window->setProperty("activeId", "QA-001");
        open(); click(window, need(scene, "confirmProjectRemoval")); QTest::qWait(200);
        click(window, need(scene, "confirmProjectRemoval")); QTest::qWait(200);
        shot(window, "remove-success");
        check(QTest::qWaitFor([&] { return !item(scene, "card-QA-001"); }, 1500), "removed card still open");
        check(w.current() == c && w.projects().size() == 2 && checkpoint(a).isEmpty()
            && checkpoint(c) == otherCheckpoint && read(af).contains("Changed") && read(bf) == beforeB && read(journal) == journalBytes,
            "fallback skip and checkpoint scope");

    }
    {
        Workspace w;
        check(w.current() == c && w.projects().size() == 2 && checkpoint(a).isEmpty(), "removal restart");
        check(read(journal) == journalBytes && read(bf) == beforeB, "restart recovered unrelated pending transaction");
        check(w.openProject(bu) && !QFile::exists(journal) && read(bf) == recoveredB, "explicit open did not recover journal");
        check(w.openProject(cu) && w.disconnectProject(cu) && w.current() == b, "earlier fallback");
        check(w.disconnectProject(bu) && w.current().isEmpty() && w.projects().isEmpty(), "last removal");
    }
    QTemporaryDir failureRoot;
    for (const auto &stage : {QString("failure"), QString("restart")}) {
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("QT_QPA_PLATFORM", "offscreen");
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::MergedChannels);
        child.start(QCoreApplication::applicationFilePath(), {"--project-remove-fault", failureRoot.path(), stage});
        check(child.waitForFinished(20000), "remove fault child timed out");
        qInfo().noquote() << child.readAll();
        check(child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0, "remove fault child failed");
    }
    qInfo("PASS project removal fallback, failure rollback and restart");
}

void testProjectRemoveFault(const QString &root, bool restart)
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QCoreApplication::setOrganizationName("TaxisTest");
    QCoreApplication::setApplicationName("ProjectRemoveFault");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root);
    const auto a = root + "/Fault";
    const auto url = QUrl::fromLocalFile(a);
    if (!restart) {
        fixture(QDir(root), "Fault");
        Workspace w;
        check(w.openProject(url), "fault fixture");
        const auto task = a + "/ergasis/QA-001.yaml";
        write(task, read(task).replace("Original", "Changed"));
        w.refresh();
        const auto checkpointBefore = checkpoint(a);
        const auto directory = QFileInfo(QSettings().fileName()).absolutePath();
        const auto permissions = QFile::permissions(directory);
        const auto snapshot = [] {
            QVariantMap result;
            QSettings settings; settings.sync();
            for (const auto &key : settings.allKeys())
                result.insert(key, settings.value(key));
            return result;
        };
        const auto oldValues = snapshot();
        check(directory != root && QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "settings fault permissions");
        check(!w.disconnectProject(url), "failed settings succeeded");
        check(QFile::setPermissions(directory, permissions), "settings permissions restore");
        check(w.current() == a && w.projects().size() == 1 && checkpoint(a) == checkpointBefore
              && oldValues == snapshot(), "same-backend rollback keys or selection");
        QSettings retry; retry.sync();
        qInfo() << "Same-backend fresh QSettings probe after permissions restored:" << retry.status();
        qInfo("PASS failed active removal without fallback, exact same-backend rollback");
    } else {
        Workspace w;
        check(w.current() == a && w.projects().size() == 1 && !checkpoint(a).isEmpty()
              && w.totalUnreadCount() == 1, "failed removal persisted wrong state after process restart");
        check(w.disconnectProject(url) && w.current().isEmpty() && w.projects().isEmpty()
              && checkpoint(a).isEmpty(), "restart retry after permissions restore");
        qInfo("PASS process restart preserves failed removal, retry succeeds on same backend");
    }
}
