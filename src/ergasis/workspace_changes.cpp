#include "workspace.hpp"

#include <QJsonDocument>
#include <QSettings>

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
    if (!project)
        return;
    const auto path = current();
    auto &pending = changes[path];
    const auto previous = pending;
    for (const auto &task : project->tasks) {
        if (task.status != "completed")
            pending.remove(task.id);
    }
    if (pending.size() == previous.size())
        return;
    const QString failure = QStringLiteral("Could not save read status. Try again.");
    if (!storeChanges(path, true)) {
        pending = previous;
        // Restore the shared QSettings cache too, in case a delayed write succeeds.
        storeChanges(path);
        feedback = failure;
    } else if (feedback == failure) {
        feedback.clear();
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
        if (snapshot.contains(it.key()) && snapshot.value(it.key()).toMap().value("status") != "completed")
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
        item["unreadCount"] = unreadCount(item.value("path").toUrl().toLocalFile());
        entry = item;
    }
}
