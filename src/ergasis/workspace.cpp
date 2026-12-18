#include "workspace.hpp"

#include "card.hpp"

#include <QCryptographicHash>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>

namespace {
int entryCount(const YAML::Node &entry)
{
    return entry.IsDefined() && entry.IsSequence() ? static_cast<int>(entry.size()) : 0;
}

}

QString Workspace::cacheKey(const QString &path)
{
    return "changeTracking/v1/" + QString::fromLatin1(
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
}

Workspace::Workspace(bool rememberProjects) : remember(rememberProjects)
{
    if (remember) {
        const auto names = QSettings().value("projectNames").toMap();
        for (const auto &path : QSettings().value("projects").toStringList())
            directories.append(projectItem(path, names.value(path, QFileInfo(path).fileName()).toString()));
    }
    refreshTimer.setSingleShot(true);
    retryTimer.setSingleShot(true);
    retryTimer.setInterval(1000);
    connect(&retryTimer, &QTimer::timeout, this, &Workspace::refresh);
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
        {"unreadCount", unreadCount(path)},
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
    readFailures.remove(path);
    feedback.clear();
    watch();
    storeProjects();
    emit changed();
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
    connect(card, &CardController::localWrite, this, [this, key](const Task &before, const Task *after) {
        if (key == current())
            recordLocalWrite(key, before, after);
    });
    connect(card, &CardController::committed, this, [this, card] {
        if (card->projectPath() == current()) {
            captureChanges(*project);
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
