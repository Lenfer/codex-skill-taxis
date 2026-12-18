#include "project.hpp"

#include <QBuffer>
#include <QCryptographicHash>
#include <QImageReader>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>

#include <functional>
#include <limits>
#include <optional>

#include <stdexcept>

#ifdef ERGASIS_TEST_FAULTS
int failLinkAt = 0;
static void linkFault(int point)
{
    if (failLinkAt == point) {
        failLinkAt = 0;
        throw std::runtime_error("Interrupted link transaction");
    }
}
#endif

namespace {

[[noreturn]] void fail(const QString &message)
{
    throw std::runtime_error(message.toStdString());
}

QByteArray read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail(path + " — " + file.errorString());
    return file.readAll();
}

QByteArray digest(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

QByteArray serialize(const YAML::Node &node)
{
    YAML::Emitter emitter;
    emitter.SetIndent(2);
    emitter << node;
    if (!emitter.good())
        fail("Could not write YAML.");
    return QByteArray(emitter.c_str()) + '\n';
}

void writeAtomically(const QString &path, const QByteArray &bytes)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        fail(path + " — " + file.errorString());
}

struct Change {
    QString path;
    QByteArray before;
    std::optional<QByteArray> after;
    bool guard = false;
};

QString transactionPath(const QDir &root)
{
    const auto canonical = QFileInfo(root.absolutePath()).canonicalFilePath();
    if (canonical.isEmpty())
        fail("Project folder unavailable: " + root.absolutePath());
    const auto statePath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (statePath.isEmpty())
        fail("Could not locate the Ergasis transaction log folder.");
    QDir state(statePath);
    if (!state.mkpath("transactions"))
        fail("Could not open the Ergasis transaction log: " + state.absolutePath());
    return state.filePath("transactions/" + QString::fromLatin1(digest(canonical.toUtf8())) + ".json");
}

QString targetPath(const QDir &root, const QString &relative)
{
    if (relative != QDir::cleanPath(relative) ||
        (relative != "ergasis.yaml" && !relative.startsWith("ergasis/")))
        fail("Invalid path in the transaction log: " + relative);
    const auto path = root.filePath(relative);
    const QFileInfo target(path);
    const auto canonicalRoot = QFileInfo(root.absolutePath()).canonicalFilePath();
    const auto parent = QFileInfo(target.absolutePath()).canonicalFilePath();
    const auto expectedParent = relative == "ergasis.yaml" ? canonicalRoot
        : canonicalRoot + '/' + QFileInfo(relative).path();
    if (target.isSymLink() || parent != expectedParent)
        fail("The transaction path changed: " + path);
    return path;
}

bool needsChange(const QDir &root, const Change &change, bool recovery)
{
    const auto path = targetPath(root, change.path);
    if (QFileInfo::exists(path)) {
        const auto current = digest(read(path));
        if (current == change.before)
            return !change.guard;
        if (recovery && change.after && current == digest(*change.after))
            return false;
    } else {
        if (change.before.isEmpty() && change.after && !change.guard)
            return true;
        if (recovery && !change.after && !change.guard)
            return false;
    }
    fail("File contents differ from the transaction log: " + path);
}

void completeTransaction(const QDir &root, const QString &journal, const QList<Change> &changes, LinkReceipt *receipt = nullptr)
{
    for (const auto &change : changes)
        needsChange(root, change, true);
    for (const auto &change : changes) {
        if (!needsChange(root, change, true))
            continue;
        const auto file = targetPath(root, change.path);
        if (change.after)
            writeAtomically(file, *change.after);
        else if (!QFile::remove(file))
            fail("Could not delete: " + file);
#ifdef ERGASIS_TEST_FAULTS
        if (receipt)
            linkFault(2);
#endif
    }
    if (!QFile::remove(journal))
        fail("Could not close the transaction log: " + journal);
}

void recover(const QDir &root, const QString &journal)
{
    if (!QFileInfo::exists(journal))
        return;
    const auto document = QJsonDocument::fromJson(read(journal));
    if (!document.isArray() || document.array().isEmpty())
        fail("Corrupt project transaction log: " + journal);
    QList<Change> changes;
    for (const auto &item : document.array()) {
        const auto entry = item.toObject();
        const auto path = entry.value("path").toString();
        const auto before = entry.value("before").toString().toLatin1();
        const auto after = entry.value("after");
        static const QRegularExpression sha("^[0-9a-f]{64}$");
        const bool creation = before.isEmpty() && after.isString() && !entry.value("guard").toBool();
        if (path.isEmpty() || (!creation && !sha.match(QString::fromLatin1(before)).hasMatch())
            || (!after.isNull() && !after.isString()))
            fail("Corrupt transaction log entry: " + journal);
        changes.append({path, before, after.isNull() ? std::nullopt
            : std::optional{QByteArray::fromBase64(after.toString().toLatin1())},
            entry.value("guard").toBool()});
    }
    completeTransaction(root, journal, changes);
}

void transact(const QDir &root, const QString &journal, const QList<Change> &changes, LinkReceipt *receipt = nullptr)
{
    if (changes.isEmpty())
        return;
    QJsonArray entries;
    for (const auto &change : changes) {
        needsChange(root, change, false);
        entries.append(QJsonObject{{"path", change.path},
            {"before", QString::fromLatin1(change.before)},
            {"after", change.after ? QJsonValue(QString::fromLatin1(change.after->toBase64())) : QJsonValue::Null},
            {"guard", change.guard}});
    }
    if (receipt) {
        for (const auto &change : changes)
            if (change.after)
                receipt->written.insert(change.path, digest(*change.after));
#ifdef ERGASIS_TEST_FAULTS
        linkFault(1);
#endif
    }
    writeAtomically(journal, QJsonDocument(entries).toJson(QJsonDocument::Compact));
    if (receipt)
        receipt->published = true;
    completeTransaction(root, journal, changes, receipt);
}

void takeLock(QLockFile &lock)
{
    lock.setStaleLockTime(0);
    if (!lock.tryLock(250))
        fail("Another operation is using this project. Try again.");
}

Task taskFrom(const QString &path, const QByteArray &bytes)
{
    const auto data = YAML::Load(bytes.toStdString());
    const auto id = value(data["id"]);
    const auto caption = value(data["caption"]);
    const auto status = value(data["status"]);
    if (id.isEmpty() || caption.trimmed().isEmpty() || status.isEmpty())
        fail(path + " requires id, caption, and status");
    return {id, caption, value(data["description"]), status, path,
            QDate::fromString(value(data["due_date"]), Qt::ISODate),
            values(data["tags"]), digest(bytes), data, QString::fromUtf8(bytes)};
}

void notifyTaskWrites(const Project &writer, const Project &before, const QList<Change> &changes)
{
    if (!writer.localWriteObserver)
        return;
    for (const auto &change : changes) {
        for (const auto &task : before.tasks) {
            if (task.relativePath != change.path || change.guard)
                continue;
            if (change.after) {
                const auto after = taskFrom(change.path, *change.after);
                writer.localWriteObserver(task, &after);
            } else {
                writer.localWriteObserver(task, nullptr);
            }
            break;
        }
    }
}

} // namespace

QString value(const YAML::Node &node)
{
    return node.IsDefined() && node.IsScalar() ? QString::fromStdString(node.Scalar()) : QString();
}

QStringList values(const YAML::Node &node)
{
    QStringList result;
    if (node.IsDefined() && node.IsSequence())
        for (const auto &item : node)
            result.append(value(item));
    return result;
}

const QStringList &taskTypes()
{
    static const QStringList types{"feature", "epic", "task", "bug"};
    return types;
}

QString taskTypeError(const YAML::Node &task)
{
    if (!taskTypes().contains(value(task["type"])))
        return "Choose a task type: feature, epic, task, or bug.";
    return {};
}

bool Task::blocked() const
{
    if (status == "blocked")
        return true;
    const auto links = data["links"];
    if (links.IsDefined() && links.IsMap())
        return !value(links["blocked_reason"]).isEmpty();
    return false;
}

Project Project::load(const QString &directory)
{
    const QDir root(directory);
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    return loadUnlocked(directory);
}

Project Project::preview(const QString &directory)
{
    // Never recover a transaction merely to display an inactive project's counts.
    const auto journal = transactionPath(QDir(directory));
    QLockFile lock(journal + ".lock");
    if (!lock.tryLock() || QFileInfo::exists(journal))
        fail("Project is being updated or needs recovery.");
    return loadUnlocked(directory);
}

Project Project::loadUnlocked(const QString &directory)
{
    Project result;
    result.root = QDir(directory);
    const auto indexPath = result.root.filePath("ergasis.yaml");
    const auto index = YAML::Load(read(indexPath).toStdString());
    const auto project = index["project"];
    const auto tasks = index["tasks"];
    if (!project.IsMap() || !tasks.IsMap())
        fail(indexPath + " requires project and tasks");
    result.name = value(project["name"]);
    result.logo = value(project["logo"]);
    if (result.name.isEmpty())
        fail(indexPath + " has no project name");
    for (const auto &entry : tasks) {
        const auto id = value(entry.first);
        const auto path = value(entry.second);
        if (!QDir::cleanPath(path).startsWith("ergasis/"))
            fail(indexPath + " must point to a task file in ergasis/");
        const auto task = taskFrom(path, read(result.localFile(path)));
        if (id != task.id || result.find(id))
            fail(indexPath + " has an invalid or duplicate ID: " + id);
        result.tasks.append(task);
    }
    return result;
}

const Task *Project::find(const QString &id) const
{
    for (const auto &task : tasks)
        if (task.id == id)
            return &task;
    return nullptr;
}

QString statusLabel(const QString &status)
{
    static const QMap<QString, QString> labels{{"backlog","Backlog"}, {"planned","Planned"},
        {"in_progress","In Progress"}, {"blocked","Blocked"}, {"in_review","In Review"},
        {"completed","Completed"}};
    return labels.value(status, status);
}

QMap<QString, TaskLinks> Project::linkIndex() const
{
    QMap<QString, TaskLinks> links;
    for (const auto &task : tasks) {
        const auto fields = task.data["links"];
        if (!fields.IsDefined() || !fields.IsMap())
            continue;
        auto &row = links[task.id];
        const auto parent = value(fields["parent"]);
        if (!parent.isEmpty())
            row.parents.append(parent);
        row.children = values(fields["children"]) + values(fields["subtasks"]);
        row.dependsOn = values(fields["depends_on"]);
        row.blocks = values(fields["blocks"]);
    }
    // Preserve declared order, then fill in one-sided links from older files.
    const auto declared = links;
    for (auto it = declared.cbegin(); it != declared.cend(); ++it) {
        for (const auto &parent : it->parents)
            links[parent].children.append(it.key());
        for (const auto &child : it->children)
            links[child].parents.append(it.key());
        for (const auto &id : it->dependsOn)
            links[id].blocks.append(it.key());
        for (const auto &id : it->blocks)
            links[id].dependsOn.append(it.key());
    }
    for (auto &row : links)
        for (auto *group : {&row.parents, &row.children, &row.dependsOn, &row.blocks}) {
            group->removeAll(QString());
            group->removeDuplicates();
        }
    return links;
}

QString Project::visibleStatus(const Task &task) const
{
    return task.status != "completed" && !blockingReasons(task).isEmpty() ? "blocked" : task.status;
}

QStringList Project::blockingReasons(const Task &task) const
{
    QStringList reasons, dependencies;
    const auto links = task.data["links"];
    if (links.IsDefined() && links.IsMap()) {
        const auto manual = value(links["blocked_reason"]);
        if (!manual.isEmpty())
            reasons.append(manual);
        dependencies = values(links["depends_on"]);
    }
    if (task.status == "blocked" && reasons.isEmpty())
        reasons.append("Legacy manual blocker");
    for (const auto &candidate : tasks) {
        const auto refs = candidate.data["links"];
        if (refs.IsDefined() && refs.IsMap() && values(refs["blocks"]).contains(task.id))
            dependencies.append(candidate.id);
    }
    dependencies.removeDuplicates();
    for (const auto &id : dependencies) {
        const auto *dependency = find(id);
        if (!dependency)
            reasons.append("Dependency " + id + " is missing");
        else if (dependency->status != "completed")
            reasons.append("Waiting for " + id + " · " + dependency->caption);
    }
    return reasons;
}

QString Project::localFile(const QString &relativePath) const
{
    const QString home = QFileInfo(root.absolutePath()).canonicalFilePath();
    const auto clean = QDir::cleanPath(relativePath);
    if (relativePath.isEmpty() || QDir::isAbsolutePath(clean) || clean == ".." || clean.startsWith("../"))
        fail("Path is outside the project: " + relativePath);
    const QFileInfo target(root.filePath(clean));
    if (home.isEmpty() || !target.canonicalFilePath().startsWith(home + '/'))
        fail("File unavailable in the project: " + relativePath);
    return target.canonicalFilePath();
}

Task Project::save(const Task &before, YAML::Node updated) const
{
    const auto journal = transactionPath(root);
    QLockFile projectLock(journal + ".lock");
    takeLock(projectLock);
    recover(root, journal);
    return saveUnlocked(before, std::move(updated));
}

Task Project::saveUnlocked(const Task &before, YAML::Node updated, bool legacyType) const
{
    const auto path = localFile(before.relativePath);
    QLockFile lock(path + ".lock");
    if (!lock.tryLock())
        fail("Another process is using this task.");
    if (digest(read(path)) != before.revision)
        fail("This task changed on disk. Copy your edits before reopening it.");
    const auto bytes = serialize(updated);
    const auto after = taskFrom(before.relativePath, bytes);
    if (after.data["type"].IsDefined() || (before.data["type"].IsDefined() && !legacyType))
        if (const auto error = taskTypeError(after.data); !error.isEmpty())
            fail(error);
    writeAtomically(path, bytes);
    if (localWriteObserver)
        localWriteObserver(before, &after);
    return after;
}

namespace {

const Task &existingTask(const Project &project, const QString &id)
{
    const auto *task = project.find(id);
    if (!task)
        fail("Task not found in this project: " + id);
    return *task;
}

const Task &confirmedTask(const Project &project, const QString &id, const QByteArray &revision)
{
    const auto &task = existingTask(project, id);
    if (task.revision != revision)
        fail("This task changed on disk. Reload it and try again.");
    return task;
}

YAML::Node relationFields(const Task &task)
{
    const auto links = task.data["links"];
    if (!links.IsDefined() || links.IsNull())
        return YAML::Node(YAML::NodeType::Map);
    if (!links.IsMap())
        fail("Invalid links for task " + task.id);
    return links;
}

QStringList parentClaims(const Project &project, const Task &child)
{
    QStringList parents;
    const auto declared = value(relationFields(child)["parent"]);
    if (!declared.isEmpty())
        parents.append(declared);
    for (const auto &candidate : project.tasks) {
        const auto links = relationFields(candidate);
        if (values(links["children"]).contains(child.id) || values(links["subtasks"]).contains(child.id))
            parents.append(candidate.id);
    }
    parents.removeDuplicates();
    return parents;
}

QStringList outgoingDependencies(const Project &project, const Task &task)
{
    auto result = values(relationFields(task)["depends_on"]);
    for (const auto &candidate : project.tasks)
        if (values(relationFields(candidate)["blocks"]).contains(task.id))
            result.append(candidate.id);
    result.removeDuplicates();
    return result;
}

QStringList tracePath(const Project &project, const QString &from, const QString &to,
                      const std::function<QStringList(const Project &, const Task &)> &next)
{
    QSet<QString> visited;
    QList<QStringList> queue{{from}};
    for (qsizetype i = 0; i < queue.size(); ++i) {
        const auto path = queue[i];
        const auto id = path.last();
        if (id == to)
            return path;
        if (visited.contains(id))
            continue;
        visited.insert(id);
        for (const auto &node : next(project, existingTask(project, id)))
            if (!visited.contains(node))
                queue.append(path + QStringList{node});
    }
    return {};
}

bool replaceId(YAML::Node links, const char *field, const QString &id, bool add)
{
    const auto current = static_cast<const YAML::Node &>(links)[field];
    if (current.IsDefined() && !current.IsNull() && !current.IsSequence())
        fail("Invalid link list: " + QString::fromUtf8(field));
    const auto original = values(current);
    if (add && original.count(id) == 1)
        return false;
    auto list = original;
    list.removeAll(id);
    if (add)
        list.append(id);
    if (list == original)
        return false;
    if (list.isEmpty()) {
        links.remove(field);
    } else {
        YAML::Node sequence(YAML::NodeType::Sequence);
        for (const auto &value : list)
            sequence.push_back(value.toStdString());
        links[field] = sequence;
    }
    return true;
}

QList<Change> relationChanges(const Project &project, QMap<QString, YAML::Node> &modified,
                              const QString &action, const QString &detail,
                              const QString &actor = QStringLiteral("Владелец"))
{
    QList<Change> result;
    for (auto it = modified.begin(); it != modified.end(); ++it) {
        const auto &task = existingTask(project, it.key());
        if (YAML::Dump(task.data) == YAML::Dump(it.value()))
            continue;
        recordEvent(it.value(), action, detail, actor);
        result.append({task.relativePath, task.revision, serialize(it.value())});
    }
    return result;
}

QByteArray git(const Project &project, const QStringList &args, const QString &failure)
{
    QProcess process;
    process.setWorkingDirectory(project.root.absolutePath());
    process.start("git", args);
    if (!process.waitForStarted() || !process.waitForFinished(15000)
        || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        fail(failure);
    return process.readAllStandardOutput();
}

bool referencesFile(const YAML::Node &node, const QString &path, int depth = 0)
{
    if (depth >= 48)
        return true;
    if (node.IsScalar()) {
        const auto scalar = QUrl::fromPercentEncoding(value(node).toUtf8()).normalized(QString::NormalizationForm_C);
        return scalar.contains(QFileInfo(path).fileName(), Qt::CaseInsensitive);
    }
    if (node.IsMap()) {
        for (const auto &entry : node)
            if (referencesFile(entry.first, path, depth + 1) || referencesFile(entry.second, path, depth + 1))
                return true;
    } else if (node.IsSequence()) {
        for (const auto &entry : node)
            if (referencesFile(entry, path, depth + 1))
                return true;
    }
    return false;
}

struct Deletion {
    TaskDeletion preview;
    QList<Change> changes;
};

QString unfinishedChild(const Project &project, const Task &task)
{
    for (const auto &child : project.tasks)
        if (child.id != task.id && child.status != "completed" && parentClaims(project, child).contains(task.id))
            return child.id;
    return {};
}

QString deletionBlocker(const QString &child)
{
    return "Unfinished subtask " + child + ". Remove the link or assign another parent first.";
}

Deletion prepareDeletion(const Project &project, const Task &task)
{
    const auto commit = QString::fromLatin1(git(project, {"rev-parse", "--verify", "HEAD^{commit}"},
        "Deletion requires a version saved in Git.").trimmed());
    const auto verifyBackup = [&](const QString &path, const QByteArray &expected) {
        const auto mode = git(project, {"--literal-pathspecs", "ls-tree", commit, "--", path},
                              "Could not verify the saved file: " + path);
        if (!mode.startsWith("100644 blob ") && !mode.startsWith("100755 blob "))
            fail("The saved Git revision has no regular file at: " + path);
        const auto saved = git(project, {"show", commit + ':' + path}, "No copy in Git: " + path);
        if (digest(saved) != expected)
            fail("The saved Git version is out of date: " + path);
    };

    const auto index = read(targetPath(project.root, "ergasis.yaml"));
    auto updatedIndex = YAML::Load(index.toStdString());
    const auto backedIndex = YAML::Load(git(project, {"show", commit + ":ergasis.yaml"},
                                            "The Ergasis index is missing from Git.").toStdString());
    const auto backedTasks = backedIndex["tasks"];
    if (!backedTasks.IsDefined() || !backedTasks.IsMap()
        || value(backedTasks[task.id.toStdString()]) != task.relativePath)
        fail("The Git version of the index has no entry for " + task.id);

    verifyBackup(task.relativePath, task.revision);
    Deletion result{{task.caption, commit, {task.relativePath}, {}, {}, {}}, {}};
    QMap<QString, YAML::Node> modified;
    for (const auto &neighbor : project.tasks) {
        if (neighbor.id == task.id)
            continue;
        auto links = YAML::Clone(relationFields(neighbor));
        bool changed = false;
        for (const auto field : {"children", "subtasks", "depends_on", "blocks"})
            changed |= replaceId(links, field, task.id, false);
        if (value(links["parent"]) == task.id)
            changed = links.remove("parent") || changed;
        if (changed) {
            auto data = YAML::Clone(neighbor.data);
            data["links"] = links;
            modified.insert(neighbor.id, data);
        }
    }
    updatedIndex["tasks"].remove(task.id.toStdString());
    result.changes.append({"ergasis.yaml", digest(index), serialize(updatedIndex)});
    result.changes.append(relationChanges(project, modified, "relation_removed", task.id));
    for (const auto &neighbor : project.tasks)
        if (neighbor.id != task.id && !modified.contains(neighbor.id))
            result.changes.append({neighbor.relativePath, neighbor.revision, std::nullopt, true});
    const auto ownedFolder = QDir::cleanPath(QFileInfo(task.relativePath).path() + '/'
                                            + QFileInfo(task.relativePath).completeBaseName()) + '/';
    auto attachments = values(task.data["attachments"]);
    const auto rounds = task.data["reviews"];
    if (rounds.IsDefined() && rounds.IsSequence()) {
        for (const auto &round : rounds) {
            const auto shots = round["screenshots"];
            if (!shots.IsDefined() || !shots.IsSequence())
                continue;
            for (const auto &shot : shots)
                if (shot.IsMap())
                    attachments.append(value(shot["path"]));
        }
    }
    for (const auto &file : attachments) {
        const auto path = QDir::cleanPath(file).normalized(QString::NormalizationForm_C);
        if (file != path || !path.startsWith(ownedFolder) || result.preview.files.contains(path))
            continue;
        bool shared = false;
        for (const auto &neighbor : project.tasks)
            if (neighbor.id != task.id && (QDir::cleanPath(neighbor.relativePath) == path || referencesFile(neighbor.data, path))) {
                shared = true;
                break;
            }
        if (shared)
            continue;
        const QFileInfo entry(project.root.filePath(path));
        const auto parent = QFileInfo(entry.absolutePath()).canonicalFilePath();
        if (entry.isDir() || entry.isSymLink() ||
            (!parent.isEmpty() && parent != project.root.canonicalPath() + '/' + QFileInfo(path).path()))
            continue;
        const auto candidate = targetPath(project.root, path);
        const auto hash = digest(read(candidate));
        verifyBackup(path, hash);
        result.preview.files.append(path);
        result.changes.append({path, hash, std::nullopt});
    }
    result.changes.append({task.relativePath, task.revision, std::nullopt});
    QByteArray evidence = commit.toLatin1();
    for (const auto &change : result.changes) {
        evidence += '\0' + change.path.toUtf8() + '\0' + change.before;
    }
    result.preview.token = QString::fromLatin1(digest(evidence));
    return result;
}

} // namespace

Task Project::replayFields(const Task &before, YAML::Node data, bool legacyType,
                           const QMap<QString, QByteArray> &images, bool redo) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    confirmedTask(fresh, before.id, before.revision);
    for (auto it = images.cbegin(); it != images.cend(); ++it) {
        const auto path = it.key();
        const auto file = targetPath(root, path);
        const bool intact = QFileInfo(file).isFile() && digest(read(file)) == it.value();
        const auto list = values(data["attachments"]);
        if (redo) {
            if (!intact)
                fail("The image was removed or changed. Restore it before retrying.");
            if (!list.contains(path))
                data["attachments"].push_back(path.toStdString());
        } else if (intact && list.count(path) == 1) {
            auto candidate = YAML::Clone(data);
            candidate["attachments"].remove(size_t(list.indexOf(path)));
            bool used = referencesFile(candidate, path);
            for (const auto &neighbor : fresh.tasks)
                if (neighbor.id != before.id && referencesFile(neighbor.data, path))
                    used = true;
            if (!used)
                data.reset(candidate);
        }
    }
    return saveUnlocked(before, data, legacyType);
}

Task Project::createTask(const QString &caption, const QString &description, const QString &type,
                         const QStringList &tags, const QString &actor) const
{
    if (caption.trimmed().isEmpty() || description.trimmed().isEmpty())
        fail("A new task needs a title and description.");
    YAML::Node card;
    card["type"] = type.toStdString();
    card["tags"] = YAML::Node(YAML::NodeType::Sequence);
    QStringList components = tags;
    for (auto &tag : components)
        tag = tag.trimmed();
    components.removeAll(QString());
    components.removeDuplicates();
    for (const auto &tag : components)
        card["tags"].push_back(tag.toStdString());
    if (const auto error = taskTypeError(card); !error.isEmpty())
        fail(error);

    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto bytes = read(targetPath(root, "ergasis.yaml"));
    auto index = YAML::Load(bytes.toStdString());
    const auto prefix = value(index["project"]["prefix"]);
    static const QRegularExpression allowedPrefix("^[A-Za-z0-9]+$");
    bool validNumber = false;
    auto number = value(index["next_number"]).toLongLong(&validNumber);
    if (!allowedPrefix.match(prefix).hasMatch() || !validNumber || number < 1)
        fail("The index requires valid project.prefix and next_number values.");
    int padding = 1;
    const QRegularExpression ids('^' + QRegularExpression::escape(prefix) + "-([0-9]+)$");
    for (const auto &task : fresh.tasks) {
        const auto suffix = ids.match(task.id).captured(1);
        if (suffix.isEmpty())
            continue;
        if (suffix.toLongLong() >= number)
            fail("next_number is lower than an assigned task number. Repair the index first.");
        if (suffix.startsWith('0'))
            padding = qMax(padding, static_cast<int>(suffix.size()));
    }
    if (!root.exists("ergasis") && !root.mkpath("ergasis"))
        fail("Could not create the tasks folder.");
    const auto id = prefix + '-' + QString::number(number).rightJustified(padding, '0');
    const auto path = "ergasis/" + id + ".yaml";
    if (number >= std::numeric_limits<qlonglong>::max() || QFileInfo::exists(root.filePath(path)))
        fail("Task number is in use or out of range: " + id);
    card["id"] = id.toStdString();
    card["caption"] = caption.trimmed().toStdString();
    card["description"] = description.toStdString();
    card["status"] = "backlog";
    recordEvent(card, "created", {}, actor);
    auto data = serialize(card);
    index["tasks"][id.toStdString()] = path.toStdString();
    index["next_number"] = number + 1;
    transact(root, journal, {{path, {}, data}, {"ergasis.yaml", digest(bytes), serialize(index)}});
    return taskFrom(path, data);
}

void Project::syncIndex(const QMap<QString, QString> &missing) const
{
    if (missing.isEmpty())
        return;
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto bytes = read(targetPath(root, "ergasis.yaml"));
    auto index = YAML::Load(bytes.toStdString());
    const auto prefix = value(index["project"]["prefix"]);
    const QRegularExpression ids('^' + QRegularExpression::escape(prefix) + "-([0-9]+)$");
    bool valid = false;
    auto next = value(index["next_number"]).toLongLong(&valid);
    if (prefix.isEmpty() || !valid || next < 1)
        fail("Invalid next_number counter or project prefix.");
    const auto previouslyAllocated = next;
    QSet<qlonglong> restoredNumbers;
    QList<Change> operations;
    for (auto it = missing.cbegin(); it != missing.cend(); ++it) {
        const auto path = it.value();
        if (!path.startsWith("ergasis/") || !path.endsWith(".yaml") || fresh.find(it.key()))
            fail("Conflicting index entry: " + it.key());
        const auto bytes = read(targetPath(root, path));
        const auto card = taskFrom(path, bytes);
        bool numberValid = false;
        const auto number = ids.match(card.id).captured(1).toLongLong(&numberValid);
        if (card.id != it.key() || !numberValid || number < previouslyAllocated
            || number == std::numeric_limits<qlonglong>::max() || restoredNumbers.contains(number))
            fail("The owner must resolve this entry. Its task number may already be in use: " + card.id);
        restoredNumbers.insert(number);
        index["tasks"][card.id.toStdString()] = path.toStdString();
        next = qMax(next, number + 1);
        operations.append({path, digest(bytes), std::nullopt, true});
    }
    index["next_number"] = next;
    operations.append({"ergasis.yaml", digest(bytes), serialize(index)});
    transact(root, journal, operations);
}

Task Project::changeStatus(const Task &before, const QString &target, const QString &branch, const QString &actor) const
{
    return changeStatusChecked(before, target, branch, actor, false);
}

Task Project::planBacklog(const Task &before) const
{
    return changeStatusChecked(before, "planned", {}, "Владелец", true);
}

Task Project::changeStatusChecked(const Task &before, const QString &target, const QString &branch,
                                  const QString &actor, bool boardPlanning) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    if (boardPlanning && fresh.visibleStatus(task) != "backlog")
        fail("Only a visible Backlog task can be planned from the board.");
    if (target == task.status)
        return task;
    const bool planning = task.status == "backlog" || task.status == "planned";
    auto data = YAML::Clone(task.data);
    if ((target == "planned" || target == "backlog") && planning) {
        // Preserve the manual and dependency overlays.
    } else if (target == "in_progress" && planning) {
        if (!fresh.blockingReasons(task).isEmpty() || branch.trimmed().isEmpty())
            fail("Starting work requires a working branch and no blockers.");
        const auto active = QString::fromUtf8(git(fresh, {"branch", "--show-current"}, "This folder has no working Git branch.")).trimmed();
        if (active != branch)
            git(fresh, {"show-ref", "--verify", "--quiet", "refs/heads/" + branch}, "Project branch not found: " + branch);
        data["git"]["branch"] = branch.toStdString();
    } else if (target == "completed" && actor == "Владелец" && task.status == "in_progress") {
        const auto assignment = static_cast<const YAML::Node &>(task.data)["assignment"];
        const auto executor = assignment.IsDefined() && assignment.IsMap() ? value(assignment["executor"]) : QString();
        const auto meta = static_cast<const YAML::Node &>(task.data)["meta"];
        const auto history = meta.IsDefined() && meta.IsMap() ? meta["history"] : YAML::Node();
        const auto creator = history.IsDefined() && history.IsSequence() && history.size() > 0
            ? value(history[0]["actor"]) : QString();
        const bool ownWork = executor == actor || (executor.isEmpty() && (creator.isEmpty() || creator == actor));
        if (!ownWork || !fresh.blockingReasons(task).isEmpty())
            fail("You can complete only your own unblocked work without a review.");
    } else {
        fail("Status change unavailable from " + statusLabel(task.status));
    }
    data["status"] = target.toStdString();
    recordEvent(data, "status_changed", statusLabel(target), actor);
    return saveUnlocked(task, data);
}

Task Project::setBlockedReason(const Task &before, const QString &reason, const QString &actor) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    if (task.status == "completed")
        fail("Completed tasks cannot be blocked.");
    auto data = YAML::Clone(task.data);
    auto fields = YAML::Clone(relationFields(task));
    const auto text = reason.trimmed();
    if (text.isEmpty()) {
        fields.remove("blocked_reason");
        if (task.status == "blocked")
            data["status"] = "in_progress";
    } else {
        fields["blocked_reason"] = text.toStdString();
    }
    data["links"] = fields;
    recordEvent(data, "blocking_changed", text, actor);
    return saveUnlocked(task, data);
}

namespace {
constexpr qint64 maxPngBytes = 16 * 1024 * 1024;

QByteArray readCapture(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        fail("Screenshot unavailable: " + path);
    const auto bytes = file.read(maxPngBytes + 1);
    if (bytes.size() > maxPngBytes || file.error() != QFile::NoError)
        fail("Cannot read screenshot within 16 MiB: " + path);
    return bytes;
}

void validateCapture(const QByteArray &bytes, const QString &path)
{
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "png");
    reader.setAutoDetectImageFormat(false);
    const auto size = reader.size();
    if (!size.isValid() || qint64(size.width()) * size.height() > 32000000 || reader.read().isNull())
        fail("Expected a valid PNG up to 32 million pixels: " + path);
}
}

ReviewReport parseReport(const YAML::Node &round)
{
    ReviewReport report;
    const auto summary = value(round["summary"]);
    const auto format = value(round["report_format"]);
    const auto files = round["files"];
    const auto shots = round["screenshots"];
    auto text = [&](const QString &s, const QString &kind = "plain") {
        report.blocks.append(QVariantMap{{"kind", kind}, {"text", s}});
    };
    if (!round["report_format"].IsDefined() && !round["report_sha256"].IsDefined()) {
        text(summary);
        if ((!shots.IsDefined() || !shots.size()) && files.IsDefined() && files.IsMap()) {
            QStringList paths;
            for (const auto &file : files)
                if (value(file.first).endsWith(".png", Qt::CaseInsensitive))
                    paths.append(value(file.first));
            paths.sort();
            if (!paths.isEmpty())
                text("Иллюстрации из файлов", "heading");
            for (const auto &path : paths)
                report.blocks.append(QVariantMap{{"kind", "image"}, {"path", path},
                    {"caption", QFileInfo(path).fileName()}});
        }
        return report;
    }
    report.legacy = false;
    if (format != "markdown-v1" || !files.IsDefined() || !files.IsMap() || summary.trimmed().isEmpty())
        fail("Invalid review report format.");
    QMap<QByteArray, QString> sorted;
    for (const auto &file : files)
        sorted.insert(value(file.first).toUtf8(), value(file.second).toLower());
    QJsonArray manifest, frames;
    for (auto it = sorted.cbegin(); it != sorted.cend(); ++it)
        manifest.append(QJsonArray{QString::fromUtf8(it.key()), it.value()});
    QSet<QString> captures;
    if (shots.IsDefined()) {
        if (!shots.IsSequence())
            fail("Invalid screenshot list.");
        for (const auto &shot : shots) {
            if (!shot.IsMap())
                fail("Invalid screenshot.");
            const auto path = value(shot["path"]);
            captures.insert(path);
            frames.append(QJsonArray{path, value(shot["caption"])});
        }
    }
    report.version = QString::fromLatin1(digest(QJsonDocument(
        QJsonArray{format, summary, manifest, frames}).toJson(QJsonDocument::Compact)));

    static const QRegularExpression image(R"(^!\[([^\]]+)\]\((.+)\)$)");
    static const QRegularExpression inlineCode(R"(\x60([^\x60]+)\x60|\*\*([^*]+)\*\*|\*([^*]+)\*)");
    QString fence;
    for (auto line : summary.split('\n')) {
        if (line.endsWith('\r'))
            line.chop(1);
        if (!fence.isEmpty()) {
            if (line.trimmed() == fence)
                fence.clear();
            else
                text(line, "code");
            continue;
        }
        if (line.startsWith("    ") || line.startsWith('\t')) {
            text(line, "code");
            continue;
        }
        if (line.startsWith("~~~") || line.startsWith(QString(3, QChar(96)))) {
            fence = line.left(3);
            continue;
        }
        if (line.startsWith("![")) {
            const auto match = image.match(line.trimmed());
            const auto caption = match.captured(1);
            const auto ref = match.captured(2);
            if (!match.hasMatch() || caption.trimmed().isEmpty())
                fail("Expected ![caption](screenshot:1) or a result PNG.");
            QVariantMap block{{"kind", "image"}, {"caption", caption}};
            if (ref.startsWith("screenshot:")) {
                const int number = ref.mid(11).toInt();
                if (number <= 0 || number > frames.size() || report.embedded.contains(number - 1)
                    || ref != "screenshot:" + QString::number(number)
                    || caption != value(shots[number - 1]["caption"]))
                    fail("Screenshot number or caption does not match.");
                report.embedded.insert(number - 1);
                block.insert("shot", number - 1);
            } else {
                if (!ref.endsWith(".png", Qt::CaseInsensitive) || ref.contains(':')
                    || QDir::isAbsolutePath(ref) || ref.startsWith("../") || QDir::cleanPath(ref) != ref
                    || !sorted.contains(ref.toUtf8()) || captures.contains(ref) || report.images.contains(ref))
                    fail("Expected a unique result PNG from --file.");
                report.images.append(ref);
                block.insert("path", ref);
            }
            report.blocks.append(block);
            continue;
        }
        if (line.startsWith("# ") || line.startsWith("## ") || line.startsWith("### ")) {
            text(line.mid(line.indexOf(' ') + 1), line.startsWith("# ") ? "title" : "heading");
            continue;
        }
        if (line.startsWith("- "))
            line.replace(0, 2, "•   ");
        // Only generated tags reach StyledText. Never feed a document loader raw Markdown.
        QString styled;
        qsizetype offset = 0;
        auto tokens = inlineCode.globalMatch(line);
        while (tokens.hasNext()) {
            const auto m = tokens.next();
            styled += line.mid(offset, m.capturedStart() - offset).toHtmlEscaped();
            const int group = m.lastCapturedIndex();
            const QString tag = group == 1 ? "code" : group == 2 ? "b" : "i";
            styled += "<" + tag + ">" + m.captured(group).toHtmlEscaped() + "</" + tag + ">";
            offset = m.capturedEnd();
        }
        text(styled + line.mid(offset).toHtmlEscaped(), "styled");
    }
    return report;
}

Task Project::requestReview(const Task &before, const QString &summary, const QStringList &paths,
                            const QString &actor, const QStringList &screenshots, const QStringList &captions) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    if ((task.status != "in_progress" && task.status != "in_review") || !fresh.blockingReasons(task).isEmpty())
        fail("Only an unblocked task in progress can be sent for review.");
    if (summary.trimmed().isEmpty() || paths.isEmpty())
        fail("A review requires a summary and result files.");
    auto data = YAML::Clone(task.data);
    auto reviews = data["reviews"];
    qlonglong number = 0;
    if (reviews.IsDefined() && reviews.IsSequence())
        for (auto old : reviews) {
            number = qMax(number, value(old["round"]).toLongLong());
            if (value(old["state"]) == "pending")
                old["state"] = "superseded";
        }
    if (number == std::numeric_limits<qlonglong>::max())
        fail("No more review round numbers are available.");
    YAML::Node review;
    review["round"] = number + 1;
    review["state"] = "pending";
    review["summary"] = summary.toStdString();
    review["requested_by"] = actor.toStdString();
    review["requested_at"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    QSet<QString> resultPaths;
    for (const auto &relative : paths) {
        if (QDir::cleanPath(relative) != relative)
            fail("Use a relative file path: " + relative);
        QFile file(fresh.localFile(relative));
        resultPaths.insert(file.fileName());
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!QFileInfo(file.fileName()).isFile() || !file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            fail("Could not read the result file: " + relative);
        review["files"][relative.toStdString()] = hash.result().toHex().toStdString();
    }
    if (screenshots.size() != captions.size())
        fail("Provide one --caption for each --screenshot.");
    QList<Change> copies;
    const QFileInfo card(task.relativePath);
    const auto directory = card.path() + '/' + card.completeBaseName();
    qint64 total = 0;
    for (qsizetype i = 0; i < screenshots.size(); ++i) {
        const auto caption = captions[i].trimmed();
        const auto input = fresh.localFile(screenshots[i]);
        if (caption.isEmpty() || resultPaths.contains(input) || !QFileInfo(input).isFile())
            fail("Use a separate screenshot file and a non-empty caption.");
        const auto bytes = readCapture(input);
        total += bytes.size();
        if (total > 4 * maxPngBytes)
            fail("Screenshots exceed 64 MiB for this round.");
        validateCapture(bytes, screenshots[i]);
        const auto path = directory + '/' + card.completeBaseName() + "-round-"
            + QString::number(number + 1) + '-' + QString::number(i + 1) + ".png";
        YAML::Node shot;
        shot["path"] = path.toStdString();
        shot["caption"] = caption.toStdString();
        review["screenshots"].push_back(shot);
        review["files"][path.toStdString()] = digest(bytes).toStdString();
        copies.append({path, {}, bytes});
    }
    review["report_format"] = "markdown-v1";
    const auto report = parseReport(review);
    for (const auto &path : report.images) {
        total += fresh.reviewImage(review, path).size();
        if (total > 4 * maxPngBytes)
            fail("Review images exceed 64 MiB.");
    }
    review["report_sha256"] = report.version.toStdString();
    reviews.push_back(review);
    data["status"] = "in_review";
    recordEvent(data, "review_requested", QString::number(number + 1), actor);
    if (copies.isEmpty())
        return saveUnlocked(task, data);
    if (task.data["type"].IsDefined())
        if (const auto error = taskTypeError(data); !error.isEmpty())
            fail(error);
    QLockFile cardLock(targetPath(root, task.relativePath) + ".lock");
    takeLock(cardLock);
    if (!root.mkpath(directory))
        fail("Could not create the screenshot directory.");
    const auto bytes = serialize(data);
    const auto after = taskFrom(task.relativePath, bytes);
    copies.append({task.relativePath, task.revision, bytes});
    transact(root, journal, copies);
    if (localWriteObserver)
        localWriteObserver(task, &after);
    return after;
}

Task Project::decideReview(const Task &before, const QString &round, bool accept, const QString &note, const QString &actor) const
{
    if (actor != "Владелец")
        fail("Only the owner can decide the review.");
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    auto data = YAML::Clone(task.data);
    auto reviews = data["reviews"];
    if (task.status != "in_review" || !reviews.IsSequence() || reviews.size() == 0)
        fail("There is no open review round.");
    auto latest = reviews[reviews.size() - 1];
    if (round.isEmpty() || value(latest["round"]) != round || value(latest["state"]) != "pending")
        fail("This round changed. Reload the task before deciding.");
    if (accept) {
        if (!fresh.blockingReasons(task).isEmpty())
            fail("This task is blocked. You can still request changes.");
        fresh.checkReview(latest);
    } else if (note.trimmed().isEmpty()) {
        fail("Add a review note before requesting changes.");
    }
    latest["state"] = accept ? "accepted" : "changes_requested";
    latest["decision_by"] = actor.toStdString();
    latest["decision_at"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    latest["note"] = note.trimmed().toStdString();
    data["status"] = accept ? "completed" : "in_progress";
    recordEvent(data, accept ? "review_accepted" : "review_returned", note);
    return saveUnlocked(task, data);
}

void Project::editRelation(const QString &id, const QByteArray &revision, const QString &operation, const QString &other,
                           const QString &actor, LinkReceipt *receipt) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &current = confirmedTask(fresh, id, revision);
    if (receipt)
        for (auto it = receipt->expected.cbegin(); it != receipt->expected.cend(); ++it)
            confirmedTask(fresh, it.key(), it.value());
    QMap<QString, YAML::Node> modified;
    const auto linksFor = [&](const Task &target) {
        if (!modified.contains(target.id)) {
            auto data = YAML::Clone(target.data);
            data["links"] = YAML::Clone(relationFields(target));
            modified.insert(target.id, data);
        }
        return modified[target.id]["links"];
    };
    const bool childOperation = operation == "add_child" || operation == "remove_child";
    if (operation == "remove_child" && !fresh.find(other)) {
        const auto links = linksFor(current);
        replaceId(links, "children", other, false);
        replaceId(links, "subtasks", other, false);
    } else if (operation == "parent" || childOperation) {
        const auto &child = childOperation ? existingTask(fresh, other) : current;
        const auto parent = operation == "add_child" ? id : operation == "remove_child" ? QString() : other;
        const auto parents = parentClaims(fresh, child);
        if (parents.size() > 1 && (receipt || operation != "parent"))
            fail("Task " + child.id + " has conflicting parents: " + parents.join(", "));
        if (operation == "add_child" && !parents.isEmpty() && !parents.contains(id))
            fail("Task " + child.id + " already has a parent. Change it from the subtask.");
        if (operation == "remove_child" && !parents.contains(id))
            fail("The parent link already changed.");
        if (!parent.isEmpty()) {
            const auto chain = tracePath(fresh, parent, child.id, parentClaims);
            if (!chain.isEmpty())
                fail("This parent link would create a cycle: " + (QStringList{child.id} + chain).join(" → "));
        }
        for (const auto &old : parents)
            if (const auto *oldParent = fresh.find(old)) {
                const auto oldLinks = linksFor(*oldParent);
                replaceId(oldLinks, "children", child.id, false);
                replaceId(oldLinks, "subtasks", child.id, false);
            }
        auto childLinks = linksFor(child);
        if (parent.isEmpty()) {
            childLinks.remove("parent");
        } else {
            childLinks["parent"] = parent.toStdString();
            replaceId(linksFor(existingTask(fresh, parent)), "children", child.id, true);
        }
    } else if (operation == "add_dependency" || operation == "remove_dependency"
            || operation == "add_block" || operation == "remove_block") {
        const bool inverse = operation.endsWith("_block");
        const bool add = operation.startsWith("add_");
        if (!add && !fresh.find(other)) {
            replaceId(linksFor(current), inverse ? "blocks" : "depends_on", other, false);
        } else {
            const auto &related = existingTask(fresh, other);
            const auto &dependent = inverse ? related : current;
            const auto &dependency = inverse ? current : related;
            if (add) {
                const auto chain = tracePath(fresh, dependency.id, dependent.id, outgoingDependencies);
                if (!chain.isEmpty())
                    fail("This dependency would create a cycle: " + (QStringList{dependent.id} + chain).join(" → "));
            }
            replaceId(linksFor(dependent), "depends_on", dependency.id, add);
            replaceId(linksFor(dependency), "blocks", dependent.id, add);
        }
    } else {
        fail("Unknown link operation.");
    }
    const auto changes = relationChanges(fresh, modified, "relations_changed", id + " · " + other, actor);
    try {
        transact(root, journal, changes, receipt);
    } catch (...) {
        // A published receipt represents a durable local transaction, even if recovery must finish it.
        if (receipt && receipt->published)
            notifyTaskWrites(*this, fresh, changes);
        throw;
    }
    notifyTaskWrites(*this, fresh, changes);
}

TaskDeletion Project::planDeletion(const QString &id, const QByteArray &revision) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, id, revision);
    if (const auto child = unfinishedChild(fresh, task); !child.isEmpty()) {
        auto reasons = deletionBlocker(child);
        try {
            prepareDeletion(fresh, task);
        } catch (const std::exception &error) {
            reasons = QString::fromUtf8(error.what()) + '\n' + reasons;
        }
        return {task.caption, {}, {}, {}, child, reasons};
    }
    return prepareDeletion(fresh, task).preview;
}

void Project::deleteTask(const QString &id, const QByteArray &revision, const QString &confirmation) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, id, revision);
    if (const auto child = unfinishedChild(fresh, task); !child.isEmpty())
        fail(deletionBlocker(child));
    const auto operation = prepareDeletion(fresh, task);
    if (confirmation.isEmpty() || operation.preview.token != confirmation)
        fail("The deletion plan changed. Review it and confirm again.");
    transact(root, journal, operation.changes);
    notifyTaskWrites(*this, fresh, operation.changes);
}

QByteArray Project::reviewImage(const YAML::Node &review, const QString &path) const
{
    const auto files = review["files"];
    if (!files.IsDefined() || !files.IsMap() || path.isEmpty() || !files[path.toStdString()].IsScalar())
        fail("Screenshot unavailable");
    const auto local = localFile(path);
    if (!QFileInfo(local).isFile())
        fail("Screenshot unavailable");
    const auto bytes = readCapture(local);
    if (digest(bytes) != value(files[path.toStdString()]).toLower().toLatin1())
        fail("Screenshot changed");
    validateCapture(bytes, path);
    return bytes;
}

QString Project::checkReview(const YAML::Node &review, const QString &requestedFile) const
{
    const auto files = review["files"];
    if (!files.IsDefined() || !files.IsMap() || !files.size())
        fail("Approval requires a new round with result files from the working tree.");

    const auto report = parseReport(review);
    if (!report.legacy && report.version != value(review["report_sha256"]))
        fail("Review report changed. Request a new round.");
    qint64 total = 0;
    auto verifyImage = [&](const QString &path) {
        total += reviewImage(review, path).size();
        if (total > 4 * maxPngBytes)
            fail("Review images exceed 64 MiB.");
    };
    for (const auto &path : report.images)
        verifyImage(path);
    static const QRegularExpression sha("^[0-9a-fA-F]{64}$");
    QSet<QString> captures;
    const auto shots = review["screenshots"];
    if (shots.IsDefined()) {
        if (!shots.IsSequence())
            fail("Invalid screenshot list.");
        for (const auto &shot : shots) {
            const auto path = shot.IsMap() ? value(shot["path"]) : QString();
            if (path.isEmpty() || captures.contains(path) || value(shot["caption"]).trimmed().isEmpty())
                fail("Invalid screenshot reference.");
            verifyImage(path);
            captures.insert(path);
        }
    }
    QString requestedPath;
    for (const auto &entry : files) {
        const auto relative = value(entry.first);
        if (captures.contains(relative))
            continue;
        const auto expected = value(entry.second);
        if (!sha.match(expected).hasMatch())
            fail("Invalid SHA-256 for result file: " + relative);
        const auto path = localFile(relative);
        QFile file(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            fail("Could not read the result file: " + relative);
        if (hash.result().toHex() != expected.toLower().toUtf8())
            fail("Result changed after review was requested: " + relative);
        if (relative == requestedFile)
            requestedPath = path;
    }
    if (!requestedFile.isEmpty() && requestedPath.isEmpty())
        fail("File is not part of this review round: " + requestedFile);
    return requestedPath;
}

void recordEvent(YAML::Node &task, const QString &action, const QString &detail, const QString &actor)
{
    YAML::Node event;
    event["actor"] = actor.toStdString();
    event["action"] = action.toStdString();
    event["at"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    if (!detail.isEmpty())
        event["detail"] = detail.toStdString();
    task["meta"]["history"].push_back(event);
}
