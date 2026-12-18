#include "workspace.hpp"

#include <QSet>
#include <QUuid>

namespace {
int entryCount(const YAML::Node &entry)
{
    return entry.IsDefined() && entry.IsSequence() ? static_cast<int>(entry.size()) : 0;
}

}

void Workspace::captureChanges(const Project &fresh)
{
    const auto path = fresh.root.absolutePath();
    loadCheckpoint(path);
    auto &projectChanges = changes[path];
    const bool firstOpen = !baselines.contains(path);
    auto &previous = baselines[path];
    bool changed = firstOpen;
    QSet<QString> present;
    for (const auto &task : fresh.tasks) {
        present.insert(task.id);
        changed |= captureTask(path, task, firstOpen);
    }
    for (auto it = previous.begin(); it != previous.end();) {
        if (present.contains(it.key())) {
            ++it;
        } else {
            projectChanges.remove(it.key());
            it = previous.erase(it);
            changed = true;
        }
    }
    if (changed)
        storeChanges(path);
}

bool Workspace::captureTask(const QString &path, const Task &task, bool firstOpen)
{
    auto &previous = baselines[path];
    auto &projectChanges = changes[path];
    const auto old = previous.value(task.id).toMap();
    if (old.contains("source") && old.value("revision").toString() == QString::fromLatin1(task.revision))
        return false;
    const auto next = baseline(task);
    previous.insert(task.id, next);
    if (firstOpen || old.value("revision").toString() == QString::fromLatin1(task.revision))
        return true;
    auto &events = projectChanges[task.id];
    const auto count = events.size();
    const auto add = [&](const QString &label, const QString &detail = {}, const QString &before = {}) {
        events.append(QVariantMap{{"id", QUuid::createUuid().toString(QUuid::WithoutBraces)},
            {"label", label}, {"detail", detail}, {"before", before}});
    };
    if (old.isEmpty()) {
        add("Task created", task.caption);
        auto event = events.last().toMap();
        event["hunks"] = yamlDiff({}, task.source, task.relativePath);
        event["coveredEvents"] = 1;
        events.last() = event;
        return true;
    }
    const auto field = [&](const QString &label, const QString &before, const QString &after) {
        if (before != after)
            add(label, after, before);
    };
    field("Title changed", old.value("caption").toString(), task.caption);
    field("Description changed", old.value("description").toString(), task.description);
    field("Status changed", statusLabel(old.value("status").toString()), statusLabel(task.status));
    field("Due date changed", old.value("due").toString(), task.due.toString(Qt::ISODate));
    field("Tags changed", old.value("tags").toStringList().join(", "), task.tags.join(", "));
    const auto additions = [&](const QString &key, const YAML::Node &entries, auto report) {
        QHash<QString, int> remaining;
        for (const auto &hash : old.value(key).toStringList())
            ++remaining[hash];
        const auto hashes = next.value(key).toStringList();
        for (qsizetype i = 0; i < hashes.size(); ++i) {
            auto &n = remaining[hashes[i]];
            if (n > 0)
                --n;
            else
                report(entries[static_cast<size_t>(i)]);
        }
    };
    additions("comments", task.data["comments"], [&](const YAML::Node &comment) {
        if (comment.IsMap())
            add("Comment added or edited", value(comment["body"]));
    });
    additions("attachments", task.data["attachments"], [&](const YAML::Node &file) {
        add("Attachment added", value(file));
    });
    const auto rounds = task.data["reviews"];
    if (entryCount(rounds) && old.value("review") != next.value("review")) {
        const auto last = rounds[rounds.size() - 1];
        if (last.IsMap())
            add("Review round updated: " + value(last["round"]), value(last["summary"]));
    }
    if (events.size() == count)
        add("Task updated");
    if (old.contains("source")) {
        const auto hunks = yamlDiff(old.value("source").toString(), task.source, task.relativePath);
        if (!hunks.isEmpty()) {
            auto event = events[count].toMap();
            event["hunks"] = hunks;
            event["coveredEvents"] = events.size() - count;
            events[count] = event;
        }
    }
    return true;
}

void Workspace::recordLocalWrite(const QString &path, const Task &before, const Task *after)
{
    loadCheckpoint(path);
    captureTask(path, before, !baselines.contains(path));
    if (after) {
        baselines[path].insert(after->id, baseline(*after));
    } else {
        baselines[path].remove(before.id);
        changes[path].remove(before.id);
    }
    storeChanges(path);
}
