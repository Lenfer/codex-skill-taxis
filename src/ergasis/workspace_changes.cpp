#include "workspace.hpp"

#include <QJsonDocument>
#include <QSettings>
#include <QUrl>
#include <algorithm>

namespace {
const QString readFailure = QStringLiteral("Could not save read status. Try again.");

bool activeTask(const QVariantMap &snapshot, const QString &id)
{
    return snapshot.contains(id) && snapshot.value(id).toMap().value("status") != "completed";
}
}

QString Workspace::message() const
{
    if (!feedback.isEmpty())
        return feedback;
    for (const auto &entry : directories) {
        const auto item = entry.toMap();
        const auto path = item.value("path").toUrl().toLocalFile();
        if (readFailures.contains(path))
            return item.value("name").toString() + " · " + path + " — " + readFailure;
    }
    return {};
}

QVariantList Workspace::taskChanges(const QString &id) const
{
    auto projectChanges = changes.constFind(current());
    return projectChanges == changes.cend() ? QVariantList{} : projectChanges->value(id);
}

void Workspace::markChangesRead(const QString &id, const QStringList &eventIds)
{
    if (!project || eventIds.isEmpty())
        return;
    auto &events = changes[current()][id];
    const auto previous = events.size();
    events.removeIf([&](const QVariant &item) {
        return eventIds.contains(item.toMap().value("id").toString());
    });
    if (events.size() != previous) {
        storeChanges(current());
        updateUnreadCounts();
        emit changed();
    }
}

void Workspace::markBoardChangesRead()
{
    if (project)
        markProjectChangesRead(QUrl::fromLocalFile(current()));
}

void Workspace::markProjectChangesRead(const QUrl &folder)
{
    const auto path = folder.toLocalFile();
    const auto connected = std::any_of(directories.cbegin(), directories.cend(), [&](const QVariant &entry) {
        return entry.toMap().value("path").toUrl() == folder;
    });
    if (!folder.isLocalFile() || !connected || !unreadCount(path))
        return;
    auto &pending = changes[path];
    const auto previous = pending;
    const auto snapshot = baselines.value(path);
    for (auto it = pending.begin(); it != pending.end();) {
        if (activeTask(snapshot, it.key()))
            it = pending.erase(it);
        else
            ++it;
    }
    if (!storeChanges(path, true)) {
        pending = previous;
        // Restore the shared QSettings cache too, in case a delayed write succeeds.
        storeChanges(path);
        readFailures.insert(path);
    } else {
        readFailures.remove(path);
    }
    updateUnreadCounts();
    emit changed();
}

bool Workspace::storeChanges(const QString &path, bool sync) const
{
    if (!remember)
        return true;
    QVariantMap unread;
    const auto &projectChanges = changes.value(path);
    for (auto it = projectChanges.cbegin(); it != projectChanges.cend(); ++it)
        if (!it.value().isEmpty())
            unread.insert(it.key(), it.value());
    // One value keeps acknowledgments and the comparison baseline in the same checkpoint.
    const QVariantMap checkpoint{{"tasks", baselines.value(path)}, {"unread", unread}};
    QSettings settings;
    settings.setValue(cacheKey(path), QJsonDocument::fromVariant(checkpoint).toJson(QJsonDocument::Compact));
    if (sync)
        settings.sync();
    return settings.status() == QSettings::NoError;
}

void Workspace::loadCheckpoint(const QString &path)
{
    auto &projectChanges = changes[path];
    if (remember && !baselines.contains(path)) {
        const auto bytes = QSettings().value(cacheKey(path)).toByteArray();
        const auto checkpoint = QJsonDocument::fromJson(bytes).toVariant().toMap();
        if (checkpoint.contains("tasks")) {
            baselines.insert(path, checkpoint.value("tasks").toMap());
            const auto unread = checkpoint.value("unread").toMap();
            for (auto it = unread.cbegin(); it != unread.cend(); ++it)
                projectChanges.insert(it.key(), it.value().toList());
        }
    }
}

qint64 Workspace::unreadCount(const QString &path) const
{
    qint64 total = 0;
    const auto snapshot = baselines.value(path);
    const auto pending = changes.value(path);
    for (auto it = pending.cbegin(); it != pending.cend(); ++it)
        if (activeTask(snapshot, it.key()))
            total += it.value().size();
    return total;
}

qint64 Workspace::totalUnreadCount() const
{
    qint64 total = 0;
    for (const auto &entry : directories)
        total += entry.toMap().value("unreadCount").toLongLong();
    return total;
}

void Workspace::updateUnreadCounts()
{
    for (auto &entry : directories) {
        auto item = entry.toMap();
        const auto path = item.value("path").toUrl().toLocalFile();
        const auto count = unreadCount(path);
        if (!count)
            readFailures.remove(path);
        item["unreadCount"] = count;
        item["readError"] = readFailures.contains(path) ? readFailure : QString();
        item["removeError"] = removeFailures.value(path);
        entry = item;
    }
}
