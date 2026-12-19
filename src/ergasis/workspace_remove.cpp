#include "workspace.hpp"

#include <QSettings>
#include <QUrl>
#include <QFileInfo>

void Workspace::dismissRemoveError(const QUrl &folder)
{
    removeFailures.remove(folder.toLocalFile());
    updateUnreadCounts();
    emit changed();
}

bool Workspace::disconnectProject(const QUrl &folder)
{
    if (!folder.isLocalFile())
        return false;
    const auto path = folder.toLocalFile();
    const auto canonical = QFileInfo(path).canonicalFilePath();
    if (!canonical.isEmpty() && canonical != path)
        return false;
    int index = -1;
    for (int i = 0; i < directories.size(); ++i)
        if (directories[i].toMap().value("path").toUrl().toLocalFile() == path) {
            index = i;
            break;
        }
    if (index < 0)
        return false;

    const bool active = current() == path;
    auto next = project;
    if (active) {
        next.reset();
        auto tryCandidate = [&](int i) {
            const auto candidate = directories[i].toMap().value("path").toUrl().toLocalFile();
            try {
                next = std::make_shared<Project>(Project::preview(candidate));
            } catch (const std::exception &) {}
        };
        for (int i = index + 1; i < directories.size() && !next; ++i)
            tryCandidate(i);
        for (int i = index - 1; i >= 0 && !next; --i)
            tryCandidate(i);
    }
    const auto selection = next ? next->root.absolutePath() : QString();
    auto remaining = directories;
    remaining.removeAt(index);
    QStringList paths;
    QVariantMap names;
    for (auto &entry : remaining) {
        auto item = entry.toMap();
        const auto folderPath = item.value("path").toUrl().toLocalFile();
        item["selected"] = folderPath == selection;
        entry = item;
        paths.append(folderPath);
        names.insert(folderPath, item.value("name"));
    }

    if (remember) {
        QSettings settings;
        const auto checkpoint = cacheKey(path);
        const QStringList keys{"projects", "projectNames", "currentProject", checkpoint};
        QVariantMap old;
        for (const auto &key : keys)
            if (settings.contains(key))
                old.insert(key, settings.value(key));
        settings.setValue("projects", paths);
        settings.setValue("projectNames", names);
        settings.setValue("currentProject", selection);
        settings.remove(checkpoint);
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            for (const auto &key : keys) {
                if (old.contains(key))
                    settings.setValue(key, old.value(key));
                else
                    settings.remove(key);
            }
            settings.sync();
            removeFailures.insert(path, "Could not save project settings. Try again.");
            updateUnreadCounts();
            emit changed();
            return false;
        }
    }
    directories = std::move(remaining);
    project = std::move(next);
    baselines.remove(path);
    changes.remove(path);
    readFailures.remove(path);
    removeFailures.remove(path);
    if (active) {
        feedback.clear();
        if (project)
            captureChanges(*project);
        previewRefresh = true;
    }
    watch();
    emit changed();
    return true;
}
