#include "project.hpp"

#include <QCryptographicHash>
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
        fail("Ошибка записи YAML.");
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
        fail("Папка проекта недоступна — " + root.absolutePath());
    const auto statePath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (statePath.isEmpty())
        fail("Не удалось определить папку журнала Эргазиса.");
    QDir state(statePath);
    if (!state.mkpath("transactions"))
        fail("Не удалось открыть журнал Эргазиса — " + state.absolutePath());
    return state.filePath("transactions/" + QString::fromLatin1(digest(canonical.toUtf8())) + ".json");
}

QString targetPath(const QDir &root, const QString &relative)
{
    if (relative != QDir::cleanPath(relative) ||
        (relative != "ergasis.yaml" && !relative.startsWith("ergasis/")))
        fail("Недопустимый путь в журнале — " + relative);
    const auto path = root.filePath(relative);
    const QFileInfo target(path);
    const auto canonicalRoot = QFileInfo(root.absolutePath()).canonicalFilePath();
    const auto parent = QFileInfo(target.absolutePath()).canonicalFilePath();
    const auto expectedParent = relative == "ergasis.yaml" ? canonicalRoot
        : canonicalRoot + '/' + QFileInfo(relative).path();
    if (target.isSymLink() || parent != expectedParent)
        fail("Путь операции изменился — " + path);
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
    fail("Файл разошёлся с журналом операции — " + path);
}

void completeTransaction(const QDir &root, const QString &journal, const QList<Change> &changes)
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
            fail("Не удалось удалить — " + file);
    }
    if (!QFile::remove(journal))
        fail("Не удалось закрыть журнал — " + journal);
}

void recover(const QDir &root, const QString &journal)
{
    if (!QFileInfo::exists(journal))
        return;
    const auto document = QJsonDocument::fromJson(read(journal));
    if (!document.isArray() || document.array().isEmpty())
        fail("Повреждён журнал проекта — " + journal);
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
            fail("Повреждена запись журнала — " + journal);
        changes.append({path, before, after.isNull() ? std::nullopt
            : std::optional{QByteArray::fromBase64(after.toString().toLatin1())},
            entry.value("guard").toBool()});
    }
    completeTransaction(root, journal, changes);
}

void transact(const QDir &root, const QString &journal, const QList<Change> &changes)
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
    writeAtomically(journal, QJsonDocument(entries).toJson(QJsonDocument::Compact));
    completeTransaction(root, journal, changes);
}

void takeLock(QLockFile &lock)
{
    lock.setStaleLockTime(0);
    if (!lock.tryLock(250))
        fail("Данные проекта заняты другой операцией. Повторите попытку.");
}

Task taskFrom(const QString &path, const QByteArray &bytes)
{
    const auto data = YAML::Load(bytes.toStdString());
    const auto id = value(data["id"]);
    const auto caption = value(data["caption"]);
    const auto status = value(data["status"]);
    if (id.isEmpty() || caption.trimmed().isEmpty() || status.isEmpty())
        fail(path + " — нужны поля id, caption и status");
    return {id, caption, value(data["description"]), status, path,
            QDate::fromString(value(data["due_date"]), Qt::ISODate),
            values(data["tags"]), digest(bytes), data};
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

Project Project::loadUnlocked(const QString &directory)
{
    Project result;
    result.root = QDir(directory);
    const auto indexPath = result.root.filePath("ergasis.yaml");
    const auto index = YAML::Load(read(indexPath).toStdString());
    const auto project = index["project"];
    const auto tasks = index["tasks"];
    if (!project.IsMap() || !tasks.IsMap())
        fail(indexPath + " — нужны project и tasks");
    result.name = value(project["name"]);
    result.logo = value(project["logo"]);
    if (result.name.isEmpty())
        fail(indexPath + " — у проекта нет имени");
    for (const auto &entry : tasks) {
        const auto id = value(entry.first);
        const auto path = value(entry.second);
        if (!QDir::cleanPath(path).startsWith("ergasis/"))
            fail(indexPath + " — карточка должна лежать в ergasis/");
        const auto task = taskFrom(path, read(result.localFile(path)));
        if (id != task.id || result.find(id))
            fail(indexPath + " — неверный или повторный ID " + id);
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
    static const QMap<QString, QString> labels{{"backlog","Бэклог"}, {"planned","Запланировано"},
        {"in_progress","В работе"}, {"blocked","Заблокировано"}, {"in_review","На ревью"},
        {"completed","Завершено"}};
    return labels.value(status, status);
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
        reasons.append("Устаревшая ручная блокировка");
    for (const auto &candidate : tasks) {
        const auto refs = candidate.data["links"];
        if (refs.IsDefined() && refs.IsMap() && values(refs["blocks"]).contains(task.id))
            dependencies.append(candidate.id);
    }
    dependencies.removeDuplicates();
    for (const auto &id : dependencies) {
        const auto *dependency = find(id);
        if (!dependency)
            reasons.append("Зависимость " + id + " отсутствует");
        else if (dependency->status != "completed")
            reasons.append("Ожидает " + id + " · " + dependency->caption);
    }
    return reasons;
}

QString Project::localFile(const QString &relativePath) const
{
    const QString home = QFileInfo(root.absolutePath()).canonicalFilePath();
    const auto clean = QDir::cleanPath(relativePath);
    if (relativePath.isEmpty() || QDir::isAbsolutePath(clean) || clean == ".." || clean.startsWith("../"))
        fail("Путь выходит за пределы проекта — " + relativePath);
    const QFileInfo target(root.filePath(clean));
    if (home.isEmpty() || !target.canonicalFilePath().startsWith(home + '/'))
        fail("Файл недоступен в проекте — " + relativePath);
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

Task Project::saveUnlocked(const Task &before, YAML::Node updated) const
{
    const auto path = localFile(before.relativePath);
    QLockFile lock(path + ".lock");
    if (!lock.tryLock())
        fail("Карточка занята другим процессом.");
    if (digest(read(path)) != before.revision)
        fail("Карточка изменилась на диске. Скопируйте свой ввод перед повторным открытием.");
    const auto bytes = serialize(updated);
    const auto after = taskFrom(before.relativePath, bytes);
    writeAtomically(path, bytes);
    return after;
}

namespace {

const Task &existingTask(const Project &project, const QString &id)
{
    const auto *task = project.find(id);
    if (!task)
        fail("В этом проекте нет задачи " + id);
    return *task;
}

const Task &confirmedTask(const Project &project, const QString &id, const QByteArray &revision)
{
    const auto &task = existingTask(project, id);
    if (task.revision != revision)
        fail("Карточка изменилась на диске. Перечитайте её и повторите операцию.");
    return task;
}

YAML::Node relationFields(const Task &task)
{
    const auto links = task.data["links"];
    if (!links.IsDefined() || links.IsNull())
        return YAML::Node(YAML::NodeType::Map);
    if (!links.IsMap())
        fail("Повреждены связи задачи " + task.id);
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
        fail("Неверный список связей — " + QString::fromUtf8(field));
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
    return "Незавершённая подзадача " + child + " — сначала снимите связь или назначьте другого родителя.";
}

Deletion prepareDeletion(const Project &project, const Task &task)
{
    const auto commit = QString::fromLatin1(git(project, {"rev-parse", "--verify", "HEAD^{commit}"},
        "Нет сохранённой версии Git. Удаление недоступно.").trimmed());
    const auto verifyBackup = [&](const QString &path, const QByteArray &expected) {
        const auto mode = git(project, {"--literal-pathspecs", "ls-tree", commit, "--", path},
                              "Не удалось проверить сохранённый файл — " + path);
        if (!mode.startsWith("100644 blob ") && !mode.startsWith("100755 blob "))
            fail("В сохранённой версии Git отсутствует обычный файл — " + path);
        const auto saved = git(project, {"show", commit + ':' + path}, "Нет копии в Git — " + path);
        if (digest(saved) != expected)
            fail("Сохранённая версия Git устарела — " + path);
    };

    const auto index = read(targetPath(project.root, "ergasis.yaml"));
    auto updatedIndex = YAML::Load(index.toStdString());
    const auto backedIndex = YAML::Load(git(project, {"show", commit + ":ergasis.yaml"},
                                            "В Git отсутствует индекс Эргазиса.").toStdString());
    const auto backedTasks = backedIndex["tasks"];
    if (!backedTasks.IsDefined() || !backedTasks.IsMap()
        || value(backedTasks[task.id.toStdString()]) != task.relativePath)
        fail("В сохранённом индексе Git отсутствует запись " + task.id);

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
    const auto attachments = values(task.data["attachments"]);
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

Task Project::createTask(const QString &caption, const QString &description, const QString &actor) const
{
    if (caption.trimmed().isEmpty() || description.trimmed().isEmpty())
        fail("У новой задачи нужны заголовок и постановка.");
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
        fail("В индексе нужны допустимые project.prefix и next_number.");
    int padding = 1;
    const QRegularExpression ids('^' + QRegularExpression::escape(prefix) + "-([0-9]+)$");
    for (const auto &task : fresh.tasks) {
        const auto suffix = ids.match(task.id).captured(1);
        if (suffix.isEmpty())
            continue;
        if (suffix.toLongLong() >= number)
            fail("next_number меньше уже выданного номера. Сначала восстановите индекс.");
        if (suffix.startsWith('0'))
            padding = qMax(padding, static_cast<int>(suffix.size()));
    }
    if (!root.exists("ergasis") && !root.mkpath("ergasis"))
        fail("Не удалось создать каталог карточек.");
    const auto id = prefix + '-' + QString::number(number).rightJustified(padding, '0');
    const auto path = "ergasis/" + id + ".yaml";
    if (number >= std::numeric_limits<qlonglong>::max() || QFileInfo::exists(root.filePath(path)))
        fail("Номер задачи занят или исчерпан — " + id);
    YAML::Node card;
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
        fail("Неверный счётчик next_number либо префикс проекта.");
    const auto previouslyAllocated = next;
    QSet<qlonglong> restoredNumbers;
    QList<Change> operations;
    for (auto it = missing.cbegin(); it != missing.cend(); ++it) {
        const auto path = it.value();
        if (!path.startsWith("ergasis/") || !path.endsWith(".yaml") || fresh.find(it.key()))
            fail("Спорная запись индекса — " + it.key());
        const auto bytes = read(targetPath(root, path));
        const auto card = taskFrom(path, bytes);
        bool numberValid = false;
        const auto number = ids.match(card.id).captured(1).toLongLong(&numberValid);
        if (card.id != it.key() || !numberValid || number < previouslyAllocated
            || number == std::numeric_limits<qlonglong>::max() || restoredNumbers.contains(number))
            fail("Запись требует решения владельца, возможно номер уже выдавался — " + card.id);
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
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    if (target == task.status)
        return task;
    const bool planning = task.status == "backlog" || task.status == "planned";
    auto data = YAML::Clone(task.data);
    if ((target == "planned" || target == "backlog") && planning) {
        // Preserve the manual and dependency overlays.
    } else if (target == "in_progress" && planning) {
        if (!fresh.blockingReasons(task).isEmpty() || branch.trimmed().isEmpty())
            fail("Начало работы требует рабочей ветки и снятия блокировок.");
        const auto active = QString::fromUtf8(git(fresh, {"branch", "--show-current"}, "В папке нет рабочей ветки Git.")).trimmed();
        if (active != branch)
            git(fresh, {"show-ref", "--verify", "--quiet", "refs/heads/" + branch}, "Ветка проекта отсутствует — " + branch);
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
            fail("Завершать без ревью можно свою работу без блокировок.");
    } else {
        fail("Переход недоступен для сохранённого статуса " + statusLabel(task.status));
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
        fail("Завершённая задача не блокируется.");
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

Task Project::requestReview(const Task &before, const QString &summary, const QStringList &paths, const QString &actor) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    if ((task.status != "in_progress" && task.status != "in_review") || !fresh.blockingReasons(task).isEmpty())
        fail("Для ревью нужна задача в работе без блокировок.");
    if (summary.trimmed().isEmpty() || paths.isEmpty())
        fail("Для ревью нужны краткий итог и файлы результата.");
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
        fail("Номер раунда исчерпан.");
    YAML::Node review;
    review["round"] = number + 1;
    review["state"] = "pending";
    review["summary"] = summary.trimmed().toStdString();
    review["requested_by"] = actor.toStdString();
    review["requested_at"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    for (const auto &relative : paths) {
        if (QDir::cleanPath(relative) != relative)
            fail("Укажите относительный путь файла — " + relative);
        QFile file(fresh.localFile(relative));
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!QFileInfo(file.fileName()).isFile() || !file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            fail("Не удалось прочитать файл результата — " + relative);
        review["files"][relative.toStdString()] = hash.result().toHex().toStdString();
    }
    reviews.push_back(review);
    data["status"] = "in_review";
    recordEvent(data, "review_requested", QString::number(number + 1), actor);
    return saveUnlocked(task, data);
}

Task Project::decideReview(const Task &before, const QString &round, bool accept, const QString &note, const QString &actor) const
{
    if (actor != "Владелец")
        fail("Решение по результату принимает владелец.");
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &task = confirmedTask(fresh, before.id, before.revision);
    auto data = YAML::Clone(task.data);
    auto reviews = data["reviews"];
    if (task.status != "in_review" || !reviews.IsSequence() || reviews.size() == 0)
        fail("Нет открытого раунда.");
    auto latest = reviews[reviews.size() - 1];
    if (round.isEmpty() || value(latest["round"]) != round || value(latest["state"]) != "pending")
        fail("Раунд изменился. Перечитайте задачу перед решением.");
    if (accept) {
        if (!fresh.blockingReasons(task).isEmpty())
            fail("Задача заблокирована. Возврат в работу доступен.");
        fresh.checkReview(latest);
    } else if (note.trimmed().isEmpty()) {
        fail("Добавьте замечание перед возвратом в работу.");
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
                           const QString &actor) const
{
    const auto journal = transactionPath(root);
    QLockFile lock(journal + ".lock");
    takeLock(lock);
    recover(root, journal);
    const auto fresh = loadUnlocked(root.absolutePath());
    const auto &current = confirmedTask(fresh, id, revision);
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
        if (parents.size() > 1 && operation != "parent")
            fail("У задачи " + child.id + " противоречивые родители: " + parents.join(", "));
        if (operation == "add_child" && !parents.isEmpty() && !parents.contains(id))
            fail("У задачи " + child.id + " уже есть родитель. Смените его в карточке подзадачи.");
        if (operation == "remove_child" && !parents.contains(id))
            fail("Родительская связь уже изменилась.");
        if (!parent.isEmpty()) {
            const auto chain = tracePath(fresh, parent, child.id, parentClaims);
            if (!chain.isEmpty())
                fail("Родительская связь замкнёт цикл: " + (QStringList{child.id} + chain).join(" → "));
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
                    fail("Зависимость замкнёт цикл: " + (QStringList{dependent.id} + chain).join(" → "));
            }
            replaceId(linksFor(dependent), "depends_on", dependency.id, add);
            replaceId(linksFor(dependency), "blocks", dependent.id, add);
        }
    } else {
        fail("Неизвестная операция со связью.");
    }
    transact(root, journal, relationChanges(fresh, modified, "relations_changed", id + " · " + other, actor));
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
        fail("Условия удаления изменились. Проверьте данные и подтвердите ещё раз.");
    transact(root, journal, operation.changes);
}

QString Project::checkReview(const YAML::Node &review, const QString &requestedFile) const
{
    const auto files = review["files"];
    if (!files.IsDefined() || !files.IsMap() || !files.size())
        fail("Для приёмки нужен новый раунд с рабочими файлами результата.");

    static const QRegularExpression sha("^[0-9a-fA-F]{64}$");
    QString requestedPath;
    for (const auto &entry : files) {
        const auto relative = value(entry.first);
        const auto expected = value(entry.second);
        if (!sha.match(expected).hasMatch())
            fail("Неверный SHA-256 файла результата — " + relative);
        const auto path = localFile(relative);
        QFile file(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
            fail("Не удалось прочитать файл результата — " + relative);
        if (hash.result().toHex() != expected.toLower().toUtf8())
            fail("Результат изменился с отправки на ревью — " + relative);
        if (relative == requestedFile)
            requestedPath = path;
    }
    if (!requestedFile.isEmpty() && requestedPath.isEmpty())
        fail("Файл не входит в этот раунд ревью — " + requestedFile);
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
