#include "workspace.hpp"

#include "card.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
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
        {"review", entryCount(rounds) ? fingerprint(rounds[rounds.size() - 1]) : QString()},
        {"source", task.source}};
}

QVariantList yamlDiff(const QString &before, const QString &after, const QString &path)
{
    if (before == after)
        return {};
    QTemporaryDir snapshots;
    if (!snapshots.isValid())
        return {};
    const auto writeSnapshot = [&](const QString &name, const QString &content) {
        QFile file(snapshots.filePath(name));
        const auto bytes = content.toUtf8();
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.flush();
    };
    if (!writeSnapshot("before", before) || !writeSnapshot("after", after))
        return {};
    QProcess git;
    git.setWorkingDirectory(snapshots.path());
    git.start("git", {"-c", "core.autocrlf=false", "diff", "--no-index", "--no-color",
        "--no-ext-diff", "--no-textconv", "--text", "--unified=2", "--", "before", "after"});
    if (!git.waitForFinished(2500) || git.exitStatus() != QProcess::NormalExit || git.exitCode() != 1)
        return {};

    static const QRegularExpression at(QStringLiteral(R"(^@@ -(\d+)(?:,\d+)? \+(\d+)(?:,\d+)? @@)"));
    static const QRegularExpression key(QStringLiteral(R"(^([a-z][a-z_0-9]*):)"));
    const auto sections = [&](const QString &source) {
        QStringList result;
        QString current;
        for (const auto &line : source.split('\n')) {
            const auto match = key.match(line);
            if (match.hasMatch())
                current = match.captured(1);
            result.append(current);
        }
        return result;
    };
    const auto oldSections = sections(before);
    const auto newSections = sections(after);
    const auto patch = QString::fromUtf8(git.readAllStandardOutput()).split('\n');
    QVariantList hunks, rows;
    QSet<QString> touchedSections;
    int oldLine = 0, newLine = 0, removed = 0, added = 0;
    const auto finishHunk = [&] {
        if (rows.isEmpty())
            return;
        hunks.append(QVariantMap{{"path", path}, {"rows", rows}, {"removed", removed}, {"added", added},
            {"section", touchedSections.size() == 1 ? *touchedSections.cbegin() : QString()}});
        rows.clear();
        touchedSections.clear();
        removed = added = 0;
    };
    for (const auto &line : patch) {
        const auto range = at.match(line);
        if (range.hasMatch()) {
            finishHunk();
            oldLine = range.captured(1).toInt();
            newLine = range.captured(2).toInt();
            continue;
        }
        if (!oldLine && !newLine)
            continue;
        if (line.isEmpty() || (line[0] != ' ' && line[0] != '-' && line[0] != '+'))
            continue;
        const bool deletion = line[0] == '-';
        const bool insertion = line[0] == '+';
        if (deletion)
            touchedSections.insert(oldSections.value(oldLine - 1));
        if (insertion)
            touchedSections.insert(newSections.value(newLine - 1));
        removed += deletion;
        added += insertion;
        rows.append(QVariantMap{{"oldLine", insertion ? 0 : oldLine++},
            {"newLine", deletion ? 0 : newLine++},
            {"kind", deletion ? "removed" : insertion ? "added" : "context"},
            {"content", line.mid(1)}});
    }
    finishHunk();
    return hunks;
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
        if (!project)
            watch();
    }
}

QVariantMap Workspace::projectItem(const QString &path, const QString &name, const QString &logo) const
{
    return {{"path", QUrl::fromLocalFile(path)}, {"name", name}, {"selected", path == current()},
        {"avatar", name.simplified().remove(' ').left(2).toUpper()},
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
    const auto links = project->linkIndex();
    for (const auto &task : project->tasks) {
        const auto row = links.value(task.id);
        const auto status = project->visibleStatus(task);
        result.append(QVariantMap{{"id", task.id}, {"caption", task.caption}, {"description", task.description}, {"status", status},
            {"revision", QString::fromLatin1(task.revision)},
            {"parents", row.parents}, {"children", row.children}, {"dependsOn", row.dependsOn}, {"blocks", row.blocks},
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
    clearPlanningMessage();
    try {
        auto loaded = Project::load(path);
        captureChanges(loaded);
        project = std::make_shared<Project>(std::move(loaded));
        const auto item = projectItem(current(), project->name);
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
    watch();
    storeProjects();
    emit changed();
}

void Workspace::clearPlanningMessage()
{
    if (!planningFeedback.isEmpty()) {
        planningFeedback.clear();
        emit planningMessageChanged();
    }
}

bool Workspace::planBacklog(const QString &path, const QString &id, const QString &revision)
{
    clearPlanningMessage();
    Task saved;
    try {
        if (!project || path != current())
            throw std::runtime_error("The active project changed.");
        const auto *task = project->find(id);
        if (!task || task->revision != revision.toLatin1())
            throw std::runtime_error("This task changed on disk. Reload it and try again.");
        saved = project->planBacklog(*task);
    } catch (const std::exception &error) {
        planningFeedback = "Could not plan " + id + " — " + QString::fromUtf8(error.what());
        emit planningMessageChanged();
        refresh();
        return false;
    }

    // A local commit advances only its own baseline, to the exact saved bytes.
    baselines[path].insert(id, baseline(saved));
    const bool checkpointSaved = storeChanges(path, true);
    for (auto &task : project->tasks)
        if (task.id == id) {
            task = saved;
            break;
        }
    planningFeedback = id + " moved to Planned";
    if (!checkpointSaved)
        planningFeedback += " — Could not save the change-tracking checkpoint.";
    emit planningMessageChanged();
    refresh();
    return true;
}

bool Workspace::taskAvailable(const QString &id) const
{
    const auto *task = project ? project->find(id) : nullptr;
    return task && QFileInfo(project->root.filePath(task->relativePath)).isFile();
}

QObject *Workspace::openCard(const QString &id)
{
    if (!project || !project->find(id))
        return nullptr;
    const auto key = project->root.canonicalPath();
    auto &stack = histories[key][id];
    if (!stack)
        stack = CardController::makeHistory();
    auto *card = new CardController(project, *project->find(id), this, stack);
    connect(card, &CardController::removed, this, [this, key, id] { histories[key].remove(id); });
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
        if (old.contains("source") && old.value("revision").toString() == QString::fromLatin1(task.revision))
            continue;
        const auto next = baseline(task);
        previous.insert(task.id, next);
        changed = true;
        if (firstOpen || old.value("revision").toString() == QString::fromLatin1(task.revision))
            continue;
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
            continue;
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
    QStringList paths;
    for (auto &entry : directories) {
        auto item = entry.toMap();
        const auto path = item.value("path").toUrl().toLocalFile();
        const QDir root(path);
        paths << path << root.filePath("ergasis") << root.filePath("ergasis.yaml");
        try {
            const auto update = [&](const Project &source) {
                QString logo;
                if (!source.logo.isEmpty()) {
                    try {
                        logo = source.localFile(source.logo);
                        paths << logo;
                    } catch (const std::exception &) {
                        // A missing avatar does not invalidate task counts.
                    }
                }
                item = projectItem(path, source.name, logo);
                int progress = 0, review = 0;
                for (const auto &task : source.tasks) {
                    paths << root.filePath(task.relativePath);
                    if (task.status != "in_progress" && task.status != "in_review")
                        continue;
                    const auto status = source.visibleStatus(task);
                    progress += status == "in_progress";
                    review += status == "in_review";
                }
                item["progress"] = progress;
                item["review"] = review;
            };
            if (path == current())
                update(*project);
            else
                update(Project::preview(path));
        } catch (const std::exception &error) {
            item["error"] = QString::fromUtf8(error.what());
            // Directory notifications alone miss in-place repairs of a broken card.
            const QDir cards(root.filePath("ergasis"));
            for (const auto &file : cards.entryList({"*.yaml", "*.yml"}, QDir::Files | QDir::NoSymLinks))
                paths << cards.filePath(file);
            if (!root.exists())
                paths << QFileInfo(path).absolutePath();
        }
        entry = item;
    }
    if (project) {
        for (const auto &task : project->tasks) {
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
    }
    paths.removeDuplicates();
    if (!paths.isEmpty())
        watcher.addPaths(paths);
}

void Workspace::refresh()
{
    if (!project) {
        watch();
        emit changed();
        return;
    }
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
        watch();
        for (auto &entry : directories) {
            auto item = entry.toMap();
            if (item.value("selected").toBool()) {
                item["error"] = feedback;
                entry = item;
            }
        }
    }
    emit changed();
}
