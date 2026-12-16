#include "project.hpp"
#include "cli_check.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <cstdio>
#include <stdexcept>

namespace {

void require(bool condition, const QString &message)
{
    if (!condition)
        throw std::runtime_error(message.toStdString());
}

const QString usage = QStringLiteral(
    "ergasis-cli [--project DIR] COMMAND [ID] [options]\n"
    "  find [TEXT] [--executor NAME] [--status VISIBLE_STATUS]  |  show ID [--full | --section FIELD [--round N] | --attachment PATH]\n"
    "  create --caption TEXT --description TEXT --type feature|epic|task|bug [--tag TAG ...]\n"
    "  update ID [--caption TEXT] [--description TEXT] [--due YYYY-MM-DD|''] [--type TYPE] [--tag TAG ...]\n"
    "            [--executor NAME] [--result TEXT] [--revision SHA256]\n"
    "  update ID --status backlog|planned|completed | --blocked-reason TEXT | --relation OP --other ID\n"
    "  comment ID --body TEXT [--reply-to COMMENT_ID]  |  start ID --branch BRANCH\n"
    "  request-review ID --summary TEXT --file PATH [--file PATH ...] [--screenshot PNG --caption TEXT ...]\n"
    "  approve ID --round N [--note TEXT]  |  return-to-work ID --round N --note TEXT\n"
    "  check  |  sync [--apply]\n"
    "  Optional --actor NAME on writes. Command output is JSON.\n");

struct Args {
    QString command;
    QString project;
    QStringList positionals;
    QMap<QString, QStringList> options;

    bool has(const QString &name) const { return options.contains(name); }
    QString get(const QString &name) const { return options.value(name).value(0); }
    QString need(const QString &name) const {
        const auto val = get(name);
        require(!val.trimmed().isEmpty(), "Укажите --" + name);
        return val;
    }
};

Args parse(QStringList args)
{
    const QMap<QString, QStringList> allowed{
        {"find", {"executor","status"}}, {"show", {"full","section","round","attachment"}},
        {"create", {"caption","description","type","tag","actor"}},
        {"update", {"caption","description","due","type","tag","executor","result","status","relation","other","blocked-reason","actor","revision"}},
        {"comment", {"body","reply-to","actor","revision"}}, {"start", {"branch","actor","revision"}},
        {"request-review", {"summary","file","screenshot","caption","actor","revision"}},
        {"approve", {"round","note","actor","revision"}}, {"return-to-work", {"round","note","actor","revision"}},
        {"check", {}}, {"sync", {"apply"}}};
    Args result;
    bool explicitProject = false;
    const auto setProject = [&](const QString &path) {
        require(!explicitProject && !path.trimmed().isEmpty(), "Укажите один непустой путь проекта.");
        result.project = path;
        explicitProject = true;
    };
    if (!args.isEmpty() && args.first() == "--project") {
        require(args.size() >= 2, "Укажите путь проекта.");
        args.removeFirst();
        setProject(args.takeFirst());
    }
    require(!args.isEmpty(), usage);
    result.command = args.takeFirst();
    require(allowed.contains(result.command), "Неизвестная команда.\n" + usage);
    for (qsizetype i = 0; i < args.size(); ++i) {
        if (!args[i].startsWith("--")) {
            result.positionals.append(args[i]);
            continue;
        }
        const auto name = args[i].mid(2);
        if (name == "project") {
            require(++i < args.size(), "Укажите путь проекта.");
            setProject(args[i]);
            continue;
        }
        require(allowed.value(result.command).contains(name), "Недопустимый параметр --" + name);
        const bool frameOption = result.command == "request-review" && (name == "screenshot" || name == "caption");
        require(name == "tag" || name == "file" || frameOption || !result.has(name), "Параметр повторён: --" + name);
        QString value;
        if (name != "apply" && name != "full") {
            require(++i < args.size(), "Не указано значение --" + name);
            value = args[i];
        }
        result.options[name].append(value);
    }
    if (!explicitProject) {
        auto dir = QDir::current();
        while (!QFileInfo::exists(dir.filePath("ergasis.yaml")))
            require(dir.cdUp(), "Индекс ergasis.yaml не найден. Укажите --project.");
        result.project = dir.absolutePath();
    }
    if (result.command == "find") {
        require(result.positionals.size() <= 1, "Передайте запрос поиска одной строкой.");
    } else {
        const bool needsId = result.command != "create" && result.command != "check" && result.command != "sync";
        require(result.positionals.size() == (needsId ? 1 : 0), "Неверное число аргументов.\n" + usage);
    }
    if (result.has("actor"))
        result.need("actor");
    return result;
}

QJsonValue json(const YAML::Node &node, int &remaining, int depth = 0)
{
    require(depth < 64 && --remaining >= 0, "Превышен предел вложенности или размера YAML для JSON.");
    if (!node.IsDefined() || node.IsNull())
        return QJsonValue::Null;
    if (node.IsSequence()) {
        QJsonArray array;
        for (const auto &item : node)
            array.append(json(item, remaining, depth + 1));
        return array;
    }
    if (node.IsMap()) {
        QJsonObject object;
        for (const auto &item : node) {
            require(item.first.IsScalar(), "Для JSON требуется строковый ключ YAML.");
            object.insert(value(item.first), json(item.second, remaining, depth + 1));
        }
        return object;
    }
    const auto scalar = value(node);
    if (node.Tag() != "!") {
        if (scalar == "true" || scalar == "false")
            return scalar == "true";
        bool valid = false;
        const auto number = scalar.toLongLong(&valid);
        if (valid && QString::number(number) == scalar)
            return number;
    }
    return scalar;
}

QJsonValue json(const YAML::Node &node)
{
    int remaining = 1000000;
    return json(node, remaining);
}

void output(FILE *stream, const QJsonValue &value)
{
    const auto encoded = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    const auto bytes = encoded.mid(1, encoded.size() - 2) + '\n';
    std::fwrite(bytes.constData(), 1, static_cast<size_t>(bytes.size()), stream);
}

void limited(QJsonObject &out, const QString &name, const QString &text, int limit)
{
    auto shortText = text.left(limit);
    if (!shortText.isEmpty() && shortText.back().isHighSurrogate())
        shortText.chop(1);
    out.insert(name, shortText);
    if (shortText.size() < text.size())
        out.insert(name + "_truncated", true);
}

QJsonObject summary(const Project &project, const Task &task)
{
    QJsonObject obj{{"id", task.id}, {"caption", task.caption}, {"status", task.status},
        {"visible_status", project.visibleStatus(task)}, {"revision", QString::fromLatin1(task.revision)}};
    if (task.due.isValid())
        obj.insert("due_date", task.due.toString(Qt::ISODate));
    if (task.data["type"].IsDefined())
        obj.insert("type", value(task.data["type"]));
    if (!task.tags.isEmpty())
        obj.insert("tags", QJsonArray::fromStringList(task.tags));
    limited(obj, "description", task.description, 600);
    const auto links = task.data["links"];
    QJsonObject relations;
    if (links.IsDefined() && links.IsMap()) {
        for (const auto field : {"parent","children","depends_on","blocks"}) {
            QStringList ids = values(links[field]);
            if (QString::fromLatin1(field) == "parent" && !value(links[field]).isEmpty())
                ids = {value(links[field])};
            if (QString::fromLatin1(field) == "children")
                ids.append(values(links["subtasks"]));
            ids.removeDuplicates();
            if (!ids.isEmpty())
                relations.insert(field, QJsonObject{{"ids", QJsonArray::fromStringList(ids.mid(0,20))}, {"total", ids.size()}});
        }
    }
    obj.insert("links", relations);
    const auto reviews = task.data["reviews"];
    if (reviews.IsDefined() && reviews.IsSequence() && reviews.size()) {
        const auto last = reviews[reviews.size() - 1];
        if (value(last["state"]) == "pending") {
            QJsonObject round{{"round", json(last["round"])}};
            limited(round, "summary", value(last["summary"]), 240);
            obj.insert("review", round);
        }
    }
    return obj;
}

QJsonValue show(const Args &args, const Project &project, const Task &task)
{
    require(args.has("full") + args.has("section") + args.has("attachment") <= 1,
            "Выберите один режим чтения: --full, --section или --attachment.");
    require(!args.has("round") || args.get("section") == "reviews", "--round требует --section reviews.");
    if (args.has("attachment")) {
        const auto path = args.need("attachment");
        require(values(task.data["attachments"]).contains(path), "Файл отсутствует среди вложений задачи.");
        QFile file(project.localFile(path));
        require(QFileInfo(file).isFile() && file.open(QIODevice::ReadOnly), "Не удалось открыть вложение.");
        const auto bytes = file.readAll();
        require(file.error() == QFile::NoError, "Ошибка чтения вложения.");
        return QJsonObject{{"path", path}, {"encoding", "base64"}, {"content", QString::fromLatin1(bytes.toBase64())}};
    }
    if (args.has("full"))
        return json(task.data);
    if (!args.has("section"))
        return summary(project, task);
    const auto name = args.need("section");
    if (name == "history") {
        const auto meta = task.data["meta"];
        return meta.IsDefined() && meta.IsMap() ? json(meta["history"]) : QJsonValue::Null;
    }
    const auto section = task.data[name.toStdString()];
    if (args.has("round")) {
        const auto number = args.need("round");
        if (section.IsDefined() && section.IsSequence())
            for (const auto &round : section)
                if (value(round["round"]) == number)
                    return json(round);
        require(false, "Раунд не найден: " + number);
    }
    return json(section);
}

QString timestamp()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

void updateFields(const Args &args, YAML::Node &data)
{
    if (args.has("caption"))
        data["caption"] = args.need("caption").trimmed().toStdString();
    if (args.has("description"))
        data["description"] = args.get("description").toStdString();
    if (args.has("type"))
        data["type"] = args.need("type").trimmed().toStdString();
    if (args.has("due")) {
        const auto due = args.get("due");
        if (due.isEmpty())
            data.remove("due_date");
        else {
            require(QDate::fromString(due, Qt::ISODate).toString(Qt::ISODate) == due, "Неверная дата YYYY-MM-DD.");
            data["due_date"] = due.toStdString();
        }
    }
    if (args.has("tag")) {
        YAML::Node tags(YAML::NodeType::Sequence);
        for (const auto &tag : args.options.value("tag"))
            if (!tag.trimmed().isEmpty()) tags.push_back(tag.trimmed().toStdString());
        data["tags"] = tags;
    }
    for (const auto field : {"executor","result"})
        if (args.has(field))
            data["assignment"][field] = args.get(field).toStdString();
}

void addComment(const Args &args, YAML::Node &data, const QString &actor)
{
    YAML::Node note;
    note["id"] = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    note["actor"] = actor.toStdString();
    note["at"] = timestamp().toStdString();
    note["body"] = args.need("body").toStdString();
    if (args.has("reply-to")) {
        const auto id = args.need("reply-to");
        bool found = false;
        for (const auto &entry : data["comments"])
            if (value(entry["id"]) == id) found = true;
        require(found, "Исходный комментарий не найден.");
        note["reply_to"] = id.toStdString();
    }
    data["comments"].push_back(note);
    recordEvent(data, "commented", {}, actor);
}

QJsonValue run(const Args &args)
{
    const auto project = Project::load(args.project);
    const auto &cmd = args.command;
    if (cmd == "check" || cmd == "sync")
        return checkOrSync(project, cmd == "sync", args.has("apply"));
    if (cmd == "find") {
        const auto query = args.positionals.value(0);
        QJsonArray result;
        for (const auto &task : project.tasks) {
            const auto text = QStringList{task.id,task.caption,task.description,task.tags.join(' ')}.join('\n');
            if (!text.contains(query, Qt::CaseInsensitive))
                continue;
            if (args.has("status") && project.visibleStatus(task) != args.need("status"))
                continue;
            if (args.has("executor")) {
                const auto assignment = task.data["assignment"];
                if (!assignment.IsDefined() || !assignment.IsMap() || value(assignment["executor"]) != args.get("executor"))
                    continue;
            }
            result.append(summary(project, task));
        }
        return result;
    }
    const bool decision = cmd == "approve" || cmd == "return-to-work";
    const auto actor = args.has("actor") ? args.need("actor") : decision ? "Владелец" : "ИИ";
    if (cmd == "create") {
        const auto created = project.createTask(args.need("caption"), args.need("description"),
                                                args.need("type").trimmed(), args.options.value("tag"), actor);
        return summary(project, created);
    }
    const auto *task = project.find(args.positionals.first());
    require(task, "Задача не найдена: " + args.positionals.first());
    if (cmd == "show")
        return show(args, project, *task);
    if (args.has("revision"))
        require(task->revision == args.need("revision").toLatin1(), "Ревизия изменилась. Перечитайте задачу.");
    if (cmd == "start")
        return summary(project, project.changeStatus(*task, "in_progress", args.need("branch"), actor));
    if (cmd == "update") {
        int special = args.has("status") + args.has("relation") + args.has("blocked-reason");
        const auto count = args.options.size() - args.has("actor") - args.has("revision") - args.has("other");
        require(count > 0 && (!special || count == 1), "Переход статуса, блокировка и связь выполняются отдельной командой.");
        require(args.has("relation") == args.has("other"), "Укажите --relation и --other вместе.");
        if (args.has("status")) {
            const auto target = args.need("status");
            require(QStringList{"backlog","planned","completed"}.contains(target), "Для этого статуса используйте команду перехода.");
            return summary(project, project.changeStatus(*task, target, {}, actor));
        }
        if (args.has("blocked-reason"))
            return summary(project, project.setBlockedReason(*task, args.get("blocked-reason"), actor));
        if (args.has("relation")) {
            project.editRelation(task->id, task->revision, args.need("relation"), args.get("other"), actor);
            const auto fresh = Project::load(args.project);
            const auto *updated = fresh.find(task->id);
            require(updated, "Задача исчезла после изменения связей.");
            return summary(fresh, *updated);
        }
    }
    if (decision)
        return summary(project, project.decideReview(*task, args.need("round"), cmd == "approve", args.get("note"), actor));
    if (cmd == "request-review") {
        args.need("file");
        return summary(project, project.requestReview(*task, args.need("summary"), args.options.value("file"), actor,
                                                       args.options.value("screenshot"), args.options.value("caption")));
    }
    auto data = YAML::Clone(task->data);
    if (cmd == "comment")
        addComment(args, data, actor);
    else {
        updateFields(args, data);
        recordEvent(data, "updated", {}, actor);
    }
    return summary(project, project.save(*task, data));
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setOrganizationName("Taxis");
    app.setApplicationName("Ergasis");
    const auto args = app.arguments().mid(1);
    if (args == QStringList{"--help"} || args == QStringList{"-h"}) {
        std::fputs(usage.toUtf8().constData(), stdout);
        return 0;
    }
    try {
        const auto input = parse(args);
        const auto result = run(input);
        output(stdout, result);
        if ((input.command == "check" || input.command == "sync") && !result.toObject().value("ok").toBool())
            return 1;
        return 0;
    } catch (const std::exception &error) {
        output(stderr, QJsonObject{{"error", QString::fromUtf8(error.what())}});
        return 1;
    }
}
