#pragma once

#include "project.hpp"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {

struct Repair {
    QString id;
    QString operation;
    QString other;
};

struct Audit {
    QJsonArray errors;
    QMap<QString, QString> missing;
    QList<Repair> repairs;
    void error(const QString &path, const QString &field, const QString &reason) {
        errors.append(QJsonObject{{"path", path}, {"field", field}, {"reason", reason}});
    }
};

YAML::Node readYaml(const QString &absolute)
{
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error((absolute + ": " + file.errorString()).toStdString());
    try {
        return YAML::Load(file.readAll().toStdString());
    } catch (const YAML::Exception &error) {
        throw std::runtime_error((absolute + ": " + QString::fromUtf8(error.what())).toStdString());
    }
}

using Graph = QMap<QString, QSet<QString>>;

void detectCycles(Graph edges, const QString &field, Audit &audit)
{
    QMap<QString, qsizetype> incoming;
    for (auto it = edges.cbegin(); it != edges.cend(); ++it) {
        incoming[it.key()] += 0;
        for (const auto &target : it.value()) ++incoming[target];
    }
    QStringList ready;
    for (auto it = incoming.cbegin(); it != incoming.cend(); ++it)
        if (it.value() == 0) ready.append(it.key());
    while (!ready.isEmpty()) {
        const auto node = ready.takeLast();
        for (const auto &target : edges.value(node))
            if (--incoming[target] == 0) ready.append(target);
        incoming.remove(node);
    }
    if (!incoming.isEmpty())
        audit.error("ergasis/", "links." + field, "Обнаружен цикл. Затронутые задачи: " + incoming.keys().join(", "));
}

void inspectCard(const Project &project, const QString &path, const YAML::Node &card, Audit &audit)
{
    const auto err = [&](const QString &field, const QString &reason) { audit.error(path,field,reason); };
    static const QStringList statuses{"backlog","planned","in_progress","in_review","completed","blocked"};
    if (value(card["caption"]).trimmed().isEmpty()) err("caption", "Нужен непустой заголовок.");
    if (!statuses.contains(value(card["status"]))) err("status", "Неизвестный статус.");
    const auto due = card["due_date"];
    if (due.IsDefined() && (value(due).isEmpty() || QDate::fromString(value(due),Qt::ISODate).toString(Qt::ISODate) != value(due)))
        err("due_date", "Ожидается дата YYYY-MM-DD.");
    if (!card["description"].IsDefined() || !card["description"].IsScalar())
        err("description", "Ожидается текст Markdown.");
    const auto meta = card["meta"];
    if (!meta.IsDefined() || !meta.IsMap()) err("meta.history", "Требуется история создания и изменений.");
    if (meta.IsDefined() && meta.IsMap()) {
        const auto history = meta["history"];
        if (!history.IsDefined() || !history.IsSequence() || history.size() == 0)
            err("meta.history", "Требуется непустой список событий.");
        if (history.IsDefined() && history.IsSequence()) {
            int i = 0;
            for (const auto &entry : history) {
                const auto name = QString("meta.history[%1]").arg(i++);
                if (!entry.IsMap() || value(entry["action"]).isEmpty() || value(entry["actor"]).isEmpty() ||
                    !QDateTime::fromString(value(entry["at"]),Qt::ISODate).isValid())
                    err(name, "Для события нужны action, actor и время at.");
            }
        }
    }
    for (const auto field : {"attachments","comments","tags","reviews"})
        if (card[field].IsDefined() && !card[field].IsSequence()) err(field, "Ожидается список.");
    if (card["type"].IsDefined())
        if (const auto error = taskTypeError(card); !error.isEmpty())
            err("type", error);
    for (const auto &relative : values(card["attachments"])) {
        try {
            if (!QFileInfo(project.localFile(relative)).isFile()) err("attachments", "Ожидается файл: " + relative);
        } catch (const std::exception &error) { err("attachments", QString::fromUtf8(error.what())); }
    }
    const auto rounds = card["reviews"];
    if (rounds.IsDefined() && rounds.IsSequence()) {
        int last = 0;
        int index = 0;
        static const QRegularExpression hash("^[0-9a-fA-F]{64}$");
        for (const auto &round : rounds) {
            const auto scope = QString("reviews[%1]").arg(index++);
            if (!round.IsMap()) { err(scope,"Ожидается словарь."); continue; }
            const auto number = value(round["round"]).toInt();
            if (number <= last) err(scope + ".round","Номера возрастают и начинаются с положительного числа.");
            last = number;
            const auto state = value(round["state"]);
            if (!QStringList{"pending","superseded","changes_requested","accepted"}.contains(state))
                err(scope + ".state", "Неизвестное состояние раунда.");
            if (state == "pending" && (static_cast<size_t>(index) != rounds.size() || value(card["status"]) != "in_review"))
                err(scope + ".state","Только последний раунд задачи на ревью может ожидать решения.");
            const auto files = round["files"];
            if (files.IsDefined() && !files.IsMap()) err(scope + ".files","Ожидается словарь путей и сумм SHA-256.");
            if (files.IsDefined() && files.IsMap())
                for (const auto &file : files) {
                    const auto relative = QDir::cleanPath(value(file.first));
                    if (value(file.first).isEmpty() || QDir::isAbsolutePath(relative) || relative == ".." || relative.startsWith("../") ||
                        !hash.match(value(file.second)).hasMatch())
                        err(scope + ".files", "Недопустимый относительный путь или SHA-256: " + value(file.first));
                }
        }
    }
}

Audit auditProject(const Project &project)
{
    Audit audit;
    const auto index = readYaml(project.localFile("ergasis.yaml"));
    const auto prefix = value(index["project"]["prefix"]);
    bool ok = false;
    const auto next = value(index["next_number"]).toLongLong(&ok);
    if (!ok || next < 1) audit.error("ergasis.yaml","next_number","Нужен положительный номер.");
    if (!QRegularExpression("^[A-Za-z0-9]+$").match(prefix).hasMatch())
        audit.error("ergasis.yaml","project.prefix","Нужен буквенно-цифровой префикс.");
    const QRegularExpression ids("^" + QRegularExpression::escape(prefix) + "-([0-9]+)$");
    QMap<QString,YAML::Node> cards;
    QMap<QString,QString> paths;
    QSet<QString> indexed;
    QSet<qlonglong> allocated;
    const auto registerCard = [&](const QString &id,const QString &path,const YAML::Node &data,bool orphan) {
        bool valid = false;
        const auto n = ids.match(id).captured(1).toLongLong(&valid);
        if (cards.contains(id)) { audit.error(path,"id","ID уже есть по пути " + paths.value(id)); return; }
        cards.insert(id,data); paths.insert(id,path);
        if (!valid || n < 1 || allocated.contains(n) || n == std::numeric_limits<qlonglong>::max()) {
            audit.error(path,"id","Недопустимый или повторяющийся номер: " + id);
        } else if (orphan) {
            if (n < next) audit.error(path,"id","Номер уже выдавался. Требуется решение владельца.");
            else audit.missing.insert(id,path);
        } else if (n >= next) {
            audit.error("ergasis.yaml","next_number","Счётчик должен превышать номер " + id);
        }
        allocated.insert(n);
        inspectCard(project,path,data,audit);
    };
    for (const auto &task : project.tasks) {
        indexed.insert(QDir::cleanPath(task.relativePath));
        registerCard(task.id,task.relativePath,task.data,false);
    }
    const auto entries = QDir(project.root.filePath("ergasis")).entryList({"*.yaml"},QDir::Files,QDir::Name);
    for (const auto &name : entries) {
        const auto path = "ergasis/" + name;
        if (!indexed.contains(path)) {
            const auto node = readYaml(project.localFile(path));
            if (!node.IsMap()) audit.error(path,"id","Ожидается карточка задачи.");
            else registerCard(value(node["id"]),path,node,true);
        }
    }
    Graph parents, dependencies;
    QMap<QPair<QString,QString>,int> parentSides, dependencySides;
    for (auto it = cards.cbegin(); it != cards.cend(); ++it) {
        const auto id = it.key();
        const auto links = it.value()["links"];
        if (!links.IsDefined()) continue;
        if (!links.IsMap()) { audit.error(paths[id],"links","Ожидается словарь."); continue; }
        for (const auto &field : QStringList{"parent","children","subtasks","depends_on","blocks"}) {
            const auto raw = links[field.toStdString()];
            if (!raw.IsDefined()) continue;
            const bool parent = field == "parent";
            if ((parent && !raw.IsScalar()) || (!parent && !raw.IsSequence())) {
                audit.error(paths[id],"links." + field,"Неверный тип ссылки."); continue;
            }
            auto targets = parent ? QStringList{value(raw)} : values(raw);
            if (targets.removeDuplicates()) audit.error(paths[id],"links." + field,"Повторяется цель связи.");
            for (const auto &other : targets) {
                if (!cards.contains(other)) { audit.error(paths[id],"links." + field,"Отсутствует цель: " + other); continue; }
                if (parent || field == "children" || field == "subtasks") {
                    const auto child = parent ? id : other;
                    const auto ancestor = parent ? other : id;
                    parents[child].insert(ancestor);
                    parentSides[{ancestor,child}] |= parent ? 1 : (field == "children" ? 2 : 0);
                } else {
                    const bool direct = field == "depends_on";
                    const auto child = direct ? id : other;
                    const auto required = direct ? other : id;
                    dependencies[child].insert(required);
                    dependencySides[{child,required}] |= direct ? 1 : 2;
                }
            }
        }
    }
    for (auto it = parents.cbegin(); it != parents.cend(); ++it)
        if (it.value().size() > 1) audit.error(paths[it.key()],"links.parent","На задачу претендуют несколько родителей.");
    detectCycles(parents,"parent",audit);
    detectCycles(dependencies,"depends_on",audit);
    for (auto it = parentSides.cbegin(); it != parentSides.cend(); ++it)
        if (it.value() != 3) audit.repairs.append({it.key().first,"add_child",it.key().second});
    for (auto it = dependencySides.cbegin(); it != dependencySides.cend(); ++it)
        if (it.value() != 3) audit.repairs.append({it.key().first,"add_dependency",it.key().second});
    return audit;
}

QJsonObject checkOrSync(const Project &project, bool sync, bool apply)
{
    const auto audit = auditProject(project);
    QJsonArray planned;
    for (auto it = audit.missing.cbegin(); it != audit.missing.cend(); ++it)
        planned.append(QJsonObject{{"operation","index"},{"id",it.key()},{"path",it.value()}});
    for (const auto &repair : audit.repairs)
        planned.append(QJsonObject{{"operation",repair.operation},{"id",repair.id},{"other",repair.other}});
    QJsonObject result{{"ok",audit.errors.isEmpty() && (sync || planned.isEmpty())},
        {"errors",audit.errors},{"repairs",planned}};
    if (apply && audit.errors.isEmpty()) {
        project.syncIndex(audit.missing);
        for (const auto &repair : audit.repairs) {
            const auto fresh = Project::load(project.root.absolutePath());
            const auto *task = fresh.find(repair.id);
            if (!task) throw std::runtime_error(("При синхронизации исчезла задача " + repair.id).toStdString());
            // Recompute the plan to avoid recreating a relation concurrently removed from both sides.
            const auto current = auditProject(fresh);
            if (!current.errors.isEmpty())
                throw std::runtime_error("Проект изменился во время синхронизации. Повторите предварительный просмотр.");
            if (std::any_of(current.repairs.cbegin(), current.repairs.cend(), [&](const Repair &item) {
                    return item.id == repair.id && item.operation == repair.operation && item.other == repair.other;
                }))
                fresh.editRelation(task->id,task->revision,repair.operation,repair.other,"ИИ");
        }
        auto after = checkOrSync(Project::load(project.root.absolutePath()),false,false);
        after.insert("requested",planned);
        return after;
    }
    return result;
}
}
