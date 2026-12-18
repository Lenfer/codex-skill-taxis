#include "workspace.hpp"
#include "card.hpp"

#include <QFileInfo>
#include <QUrl>

void Workspace::watch()
{
    QStringList paths;
    bool retry = false;
    for (auto &entry : directories) {
        auto item = entry.toMap();
        const auto path = item.value("path").toUrl().toLocalFile();
        const QDir root(path);
        loadCheckpoint(path);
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
            else {
                const auto source = Project::preview(path);
                captureChanges(source);
                update(source);
            }
        } catch (const std::exception &error) {
            retry = true;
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
    updateUnreadCounts();
    if (retry && !retryTimer.isActive())
        retryTimer.start();
    else if (!retry)
        retryTimer.stop();
    paths.removeDuplicates();
    const auto watched = watcher.directories() + watcher.files();
    QStringList added, removed;
    for (const auto &path : paths)
        if (!watched.contains(path) && QFileInfo::exists(path))
            added.append(path);
    for (const auto &path : watched)
        if (!paths.contains(path))
            removed.append(path);
    if (!added.isEmpty()) {
        const auto failed = watcher.addPaths(added);
        // Verify new subscriptions once; a replacement may have happened before they were installed.
        if (failed.size() < added.size())
            refreshTimer.start();
    }
    if (!removed.isEmpty())
        watcher.removePaths(removed);
}

void Workspace::refresh()
{
    if (!project) {
        watch();
        emit changed();
        return;
    }
    try {
        auto fresh = previewRefresh ? Project::preview(current()) : Project::load(current());
        captureChanges(fresh);
        *project = std::move(fresh);
        for (auto *card : findChildren<CardController *>(QString(), Qt::FindDirectChildrenOnly))
            if (card->projectPath() == current())
                card->refresh();
        feedback.clear();
        watch();
        // A subscription readback may schedule another check for newly watched paths.
        // Once it settles, ordinary independent watcher refreshes resume their usual behavior.
        if (previewRefresh && !refreshTimer.isActive())
            previewRefresh = false;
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
        if (!retryTimer.isActive())
            retryTimer.start();
    }
    emit changed();
}
