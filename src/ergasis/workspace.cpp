#include "workspace.hpp"

#include "card.hpp"

#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonDocument>
#include <QUuid>
#include <QSet>
#include <QSettings>
#include <QUrl>

namespace {
int entryCount(const YAML::Node &entry)
{
    return entry.IsDefined() && entry.IsSequence() ? static_cast<int>(entry.size()) : 0;
}

QString fingerprint(const YAML::Node &entry)
{
    const auto bytes = QByteArray::fromStdString(YAML::Dump(entry));
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QStringList fingerprints(const YAML::Node &entries)
{
    QStringList result;
    if (entries.IsDefined() && entries.IsSequence())
        for (const auto &entry : entries)
            result.append(fingerprint(entry));
    return result;
}

QVariantMap baseline(const Task &task)
{
    const auto rounds = task.data["reviews"];
    return {{"revision", QString::fromLatin1(task.revision)}, {"caption", task.caption},
        {"description", task.description}, {"status", task.status}, {"due", task.due.toString(Qt::ISODate)},
        {"tags", task.tags}, {"comments", fingerprints(task.data["comments"])},
        {"attachments", fingerprints(task.data["attachments"])},
        {"review", entryCount(rounds) ? fingerprint(rounds[rounds.size() - 1]) : QString()}};
}

QString cacheKey(const QString &path)
{
    return "changeTracking/v1/" + QString::fromLatin1(
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
}

}

Workspace::Workspace(bool rememberProjects) : remember(rememberProjects)
{
    if (remember) {
        const auto names = QSettings().value("projectNames").toMap();
        for (const auto &path : QSettings().value("projects").toStringList())
            directories.append(projectItem(path, names.value(path, QFileInfo(path).fileName()).toString()));
    }
    refreshTimer.setSingleShot(true);
    refreshTimer.setInterval(220);
    connect(&refreshTimer, &QTimer::timeout, this, &Workspace::refresh);
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this] { refreshTimer.start(); });
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] { refreshTimer.start(); });
    if (remember) {
        const auto selected = QSettings().value("currentProject").toString();
        if (!selected.isEmpty())
            openProject(QUrl::fromLocalFile(selected));
    }
}

QVariantMap Workspace::projectItem(const QString &path, const QString &name, const QString &logo) const
{
    return {{"path", QUrl::fromLocalFile(path)}, {"name", name}, {"selected", path == current()},
        {"avatar", name.trimmed().left(2).toUpper()},
        {"icon", logo.isEmpty() ? QUrl() : QUrl::fromLocalFile(logo)}};
}

QString Workspace::current() const
{
    return project ? project->root.absolutePath() : QString();
}

QVariantList Workspace::tasks() const
{
    QVariantList result;
    if (!project)
        return result;
    for (const auto &task : project->tasks) {
        const auto status = project->visibleStatus(task);
        result.append(QVariantMap{{"id", task.id}, {"caption", task.caption}, {"description", task.description}, {"status", status},
            {"statusLabel", statusLabel(status)}, {"due", task.due.toString(Qt::ISODate)},
            {"tags", task.tags}, {"unread", !taskChanges(task.id).isEmpty()},
            {"level", value(task.data["level"])}, {"changeCount", taskChanges(task.id).size()},
            {"blockReason", status == "blocked" ? project->blockingReasons(task).join(" · ") : QString()},
            {"attachments", entryCount(task.data["attachments"])}, {"comments", entryCount(task.data["comments"])}});
    }
    return result;
}

bool Workspace::openProject(const QUrl &folder)
{
    if (!folder.isLocalFile())
        return false;
    const auto canonical = QFileInfo(folder.toLocalFile()).canonicalFilePath();
    const auto path = canonical.isEmpty() ? QDir::cleanPath(folder.toLocalFile()) : canonical;
    if (project && current() == path)
        return true;
    try {
        auto loaded = Project::load(path);
        QString logo;
        if (!loaded.logo.isEmpty())
            try {
                logo = loaded.localFile(loaded.logo);
            } catch (const std::exception &) {
            }
        captureChanges(loaded);
        project = std::make_shared<Project>(std::move(loaded));
        const auto item = projectItem(current(), project->name, logo);
        bool known = false;
        for (auto &entry : directories) {
            auto old = entry.toMap();
            if (old.value("path") == item.value("path")) {
                entry = item;
                known = true;
            } else {
                old["selected"] = false;
                entry = old;
            }
        }
        if (!known)
            directories.append(item);
        storeProjects();
        feedback.clear();
        watch();
        emit changed();
        return true;
    } catch (const std::exception &error) {
        feedback = path + " — " + QString::fromUtf8(error.what());
        for (auto &entry : directories) {
            auto item = entry.toMap();
            if (item.value("path").toUrl().toLocalFile() == path) {
                item["error"] = feedback;
                entry = item;
                break;
            }
        }
        emit changed();
        return false;
    }
}

void Workspace::storeProjects()
{
    if (!remember)
        return;
    QStringList paths;
    QVariantMap names;
    for (const auto &entry : directories) {
        const auto item = entry.toMap();
        const auto path = item.value("path").toUrl().toLocalFile();
        paths.append(path);
        names.insert(path, item.value("name"));
    }
    QSettings settings;
    settings.setValue("projects", paths);
    settings.setValue("projectNames", names);
    settings.setValue("currentProject", current());
}

void Workspace::disconnectProject(const QUrl &folder)
{
    // The active project stays attached until the user switches away.
    if (!folder.isLocalFile() || current() == folder.toLocalFile())
        return;
    directories.removeIf([&](const QVariant &entry) { return entry.toMap().value("path").toUrl() == folder; });
    const auto path = folder.toLocalFile();
    baselines.remove(path);
    if (remember)
        QSettings().remove(cacheKey(path));
    changes.remove(path);
    feedback.clear();
    storeProjects();
    emit changed();
}

QObject *Workspace::openCard(const QString &id)
{
    if (!project || !project->find(id))
        return nullptr;
    auto *card = new CardController(project, *project->find(id), this);
    connect(card, &CardController::committed, this, [this, card] {
        if (card->projectPath() == current()) {
            if (const auto *saved = project->find(card->id())) {
                baselines[current()].insert(saved->id, baseline(*saved));
                storeChanges(current());
            }
            watch();
            emit changed();
        }
    });
    return card;
}

void Workspace::closeCard(QObject *card)
{
    if (card && card->parent() == this)
        card->deleteLater();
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
        emit changed();
    }
}

void Workspace::storeChanges(const QString &path) const
{
    if (!remember)
        return;
    QVariantMap unread;
    const auto &projectChanges = changes.value(path);
    for (auto it = projectChanges.cbegin(); it != projectChanges.cend(); ++it)
        if (!it.value().isEmpty())
            unread.insert(it.key(), it.value());
    // One value keeps acknowledgments and the comparison baseline in the same checkpoint.
    const QVariantMap checkpoint{{"tasks", baselines.value(path)}, {"unread", unread}};
    QSettings().setValue(cacheKey(path), QJsonDocument::fromVariant(checkpoint).toJson(QJsonDocument::Compact));
}

void Workspace::captureChanges(const Project &fresh)
{
    const auto path = fresh.root.absolutePath();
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
    const bool firstOpen = !baselines.contains(path);
    auto &previous = baselines[path];
    bool changed = firstOpen;
    QSet<QString> present;
    for (const auto &task : fresh.tasks) {
        present.insert(task.id);
        const auto old = previous.value(task.id).toMap();
        if (old.value("revision").toString() == QString::fromLatin1(task.revision))
            continue;
        const auto next = baseline(task);
        previous.insert(task.id, next);
        changed = true;
        if (firstOpen)
            continue;
        auto &events = projectChanges[task.id];
        const auto count = events.size();
        const auto add = [&](const QString &label, const QString &detail = {}, const QString &before = {}) {
            events.append(QVariantMap{{"id", QUuid::createUuid().toString(QUuid::WithoutBraces)},
                {"label", label}, {"detail", detail}, {"before", before}});
        };
        if (old.isEmpty()) {
            add("Создана задача", task.caption);
            continue;
        }
        const auto field = [&](const QString &label, const QString &before, const QString &after) {
            if (before != after)
                add(label, after, before);
        };
        field("Изменён заголовок", old.value("caption").toString(), task.caption);
        field("Изменено описание", old.value("description").toString(), task.description);
        field("Изменён статус", statusLabel(old.value("status").toString()), statusLabel(task.status));
        field("Изменён срок", old.value("due").toString(), task.due.toString(Qt::ISODate));
        field("Изменены теги", old.value("tags").toStringList().join(", "), task.tags.join(", "));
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
                add("Новый или изменённый комментарий", value(comment["body"]));
        });
        additions("attachments", task.data["attachments"], [&](const YAML::Node &file) {
            add("Добавлено вложение", value(file));
        });
        const auto rounds = task.data["reviews"];
        if (entryCount(rounds) && old.value("review") != next.value("review")) {
            const auto last = rounds[rounds.size() - 1];
            if (last.IsMap())
                add("Изменён раунд " + value(last["round"]), value(last["summary"]));
        }
        if (events.size() == count)
            add("Обновлена карточка");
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

void Workspace::watch()
{
    const auto previous = watcher.directories() + watcher.files();
    if (!previous.isEmpty())
        watcher.removePaths(previous);
    if (!project)
        return;
    QStringList paths{current(), project->root.filePath("ergasis"), project->root.filePath("ergasis.yaml")};
    for (const auto &task : project->tasks) {
        paths.append(project->root.filePath(task.relativePath));
        const auto rounds = task.data["reviews"];
        if (task.status != "in_review" || !rounds.IsDefined() || !rounds.IsSequence() || !rounds.size())
            continue;
        const auto files = rounds[rounds.size() - 1]["files"];
        if (!files.IsDefined() || !files.IsMap())
            continue;
        for (const auto &file : files)
            try {
                const auto path = project->localFile(value(file.first));
                paths.append(path);
                paths.append(QFileInfo(path).absolutePath());
            } catch (const std::exception &) {
            }
    }
    paths.removeDuplicates();
    watcher.addPaths(paths);
}

void Workspace::refresh()
{
    if (!project)
        return;
    try {
        auto fresh = Project::load(current());
        captureChanges(fresh);
        *project = std::move(fresh);
        for (auto *card : findChildren<CardController *>(QString(), Qt::FindDirectChildrenOnly))
            if (card->projectPath() == current())
                card->refresh();
        feedback.clear();
        watch();
    } catch (const std::exception &error) {
        feedback = QString::fromUtf8(error.what());
    }
    emit changed();
}
