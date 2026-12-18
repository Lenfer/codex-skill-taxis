#include "workspace.hpp"
#include "card.hpp"
#include <QFile>
#include <QTemporaryDir>
#include <stdexcept>

namespace {
void check(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}
void write(const QString &path, const QByteArray &text)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(text) == text.size(), "fixture write");
}
QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "fixture read");
    return file.readAll();
}
}

void testLocalUnread()
{
    QTemporaryDir temp;
    check(temp.isValid(), "fixture directory");
    const QDir root(temp.path());
    check(root.mkpath("ergasis"), "fixture cards");
    const auto first = root.filePath("ergasis/QA-001.yaml");
    const auto second = root.filePath("ergasis/QA-002.yaml");
    const auto index = root.filePath("ergasis.yaml");
    write(index, "schema_version: 1\nproject: {name: Local, prefix: QA}\nnext_number: 3\ntasks: {QA-001: ergasis/QA-001.yaml, QA-002: ergasis/QA-002.yaml}\n");
    write(first, "id: QA-001\ncaption: First\nstatus: backlog\ntype: task\nmeta: {history: [{action: created, actor: Test}]}\n");
    write(second, "id: QA-002\ncaption: Second\nstatus: backlog\ntype: task\nmeta: {history: [{action: created, actor: Test}]}\n");
    Workspace workspace(false);
    check(workspace.openProject(QUrl::fromLocalFile(root.canonicalPath())), "open project");
    auto *card = qobject_cast<CardController *>(workspace.openCard("QA-001"));
    check(card, "open card");
    // Write an external comment before the watcher has an opportunity to run.
    write(first, read(first) + "comments: [{id: C-1, body: External}]\n");
    check(card->setBlockedReason("Own edit"), "merge local blocker");
    check(workspace.totalUnreadCount() == 1 && workspace.taskChanges("QA-001").size() == 1,
          "external comment was swallowed by local save");
    write(first, read(first).replace("External", "External edit"));
    check(card->setBlockedReason("Own edit"), "adopt external revision");
    check(workspace.totalUnreadCount() == 2, "no-op local save swallowed external edit");
    check(card->editRelation("add_dependency", "QA-002"), "local mirrored relation");
    workspace.refresh();
    check(workspace.totalUnreadCount() == 2 && workspace.taskChanges("QA-002").isEmpty(), "local relation generated unread event");
    check(card->replay(false) && card->replay(true), "relation undo/redo");
    workspace.refresh();
    check(workspace.totalUnreadCount() == 2 && workspace.taskChanges("QA-002").isEmpty(), "relation replay generated unread event");
#ifdef ERGASIS_TEST_FAULTS
    failLinkAt = 2;
    check(!card->editRelation("remove_dependency", "QA-002"), "link journal fault missing");
    workspace.refresh();
    check(workspace.totalUnreadCount() == 2 && workspace.taskChanges("QA-002").isEmpty(), "recovered local relation generated event");
    check(card->editRelation("remove_dependency", "QA-002") && card->editRelation("add_dependency", "QA-002"), "relation retry");
#endif
#ifndef Q_OS_WIN
    // The existing deletion precondition is a known backed-up snapshot. Simulate Git output locally.
    const auto commands = root.filePath("commands");
    check(root.mkpath(commands), "test commands");
    const auto git = QDir(commands).filePath("git");
    write(git, R"SH(#!/bin/sh
case "$1" in
    rev-parse) printf '%s\n' aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa ;;
    --literal-pathspecs) printf '100644 blob test\t%s\n' "$5" ;;
    show) /bin/cat "${2#*:}" ;;
    *) exit 1 ;;
esac
)SH");
    check(QFile::setPermissions(git, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner), "enable Git verifier");
    const auto oldPath = qgetenv("PATH");
    qputenv("PATH", commands.toUtf8() + ':' + oldPath);
    const auto plan = card->prepareDeletion();
    const bool deleted = card->confirmDeletion(plan.value("token").toString());
    qputenv("PATH", oldPath);
    check(deleted && workspace.totalUnreadCount() == 0 && workspace.taskChanges("QA-002").isEmpty(),
          "local deletion left stale count or marked neighbor unread");
#endif
    qInfo("PASS local merged writes, mirrored links, undo/redo and immediate deletion counts");
}
