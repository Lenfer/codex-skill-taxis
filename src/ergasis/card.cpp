#include "card.hpp"
#include <QScopedValueRollback>

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFile>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QSet>
#include <QMimeData>
#include <QProcess>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextCursor>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTimer>
#include <QTextTable>
#include <QUuid>
#include <stdexcept>

namespace {
void require(bool condition, const char *error)
{
    if (!condition)
        throw std::runtime_error(error);
}

size_t items(const YAML::Node &node)
{
    return node.IsDefined() && node.IsSequence() ? node.size() : 0;
}

QString actorLabel(const QString &actor)
{
    if (actor == "Владелец")
        return "Owner";
    if (actor == "ИИ")
        return "AI";
    return actor;
}

QTextDocument &document(QQuickTextDocument *editor)
{
    require(editor && editor->textDocument(), "The editor isn't open yet.");
    return *editor->textDocument();
}

QTextCursor cursorAt(QTextDocument &doc, int position)
{
    auto cursor = QTextCursor(&doc);
    cursor.setPosition(qBound(0, position, doc.characterCount() - 1));
    return cursor;
}

QString commentReference(const YAML::Node &entry, size_t index)
{
    return QString::number(index) + ':' + QString::fromLatin1(
        QCryptographicHash::hash(QByteArray::fromStdString(YAML::Dump(entry)), QCryptographicHash::Sha256).toHex());
}

size_t commentIndex(const YAML::Node &notes, const QString &reference)
{
    bool ok = false;
    const auto index = reference.section(':', 0, 0).toULongLong(&ok);
    require(ok && index < items(notes) && commentReference(notes[index], index) == reference,
            "This comment changed. Reload it before saving.");
    return index;
}

QString editorMarkdown(const QTextDocument &source)
{
    std::unique_ptr<QTextDocument> copy(source.clone());
    struct Mark {
        int position;
        int length;
        QString replacement;
        bool image;
    };
    QList<Mark> marks;
    for (auto block = copy->begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            const auto style = fragment.charFormat();
            if (style.isImageFormat()) {
                const auto image = style.toImageFormat();
                if (image.width() > 0)
                    marks.append({fragment.position(), fragment.length(), "<img src=\"" + image.name().toHtmlEscaped()
                        + "\" width=\"" + QString::number(qRound(image.width())) + "\">", true});
            } else if (style.fontUnderline() && !style.isAnchor()) {
                marks.append({fragment.position(), fragment.length(), {}, false});
            }
        }
    QList<QPair<QString, QString>> replacements;
    QString prefix(QChar(0xE000));
    const auto existingText = source.toPlainText();
    while (existingText.contains(prefix))
        prefix += QChar(0xE000);
    const auto marker = [&](const QString &replacement) {
        const auto key = prefix + QString::number(replacements.size()) + QChar(0xE001);
        replacements.append({key, replacement});
        return key;
    };
    for (auto it = marks.crbegin(); it != marks.crend(); ++it) {
        auto cursor = cursorAt(*copy, it->position + it->length);
        if (it->image) {
            cursor.setPosition(it->position, QTextCursor::KeepAnchor);
            cursor.insertText(marker(it->replacement), QTextCharFormat());
        } else {
            cursor.insertText(marker("</u>"), QTextCharFormat());
            cursor.setPosition(it->position);
            cursor.insertText(marker("<u>"), QTextCharFormat());
        }
    }
    auto result = copy->toMarkdown(QTextDocument::MarkdownDialectGitHub);
    for (const auto &[key, replacement] : replacements)
        result.replace(key, replacement);
    return result;
}

void readMarkdown(QTextDocument &doc, const QString &markdown)
{
    static const QRegularExpression supported(
        R"markup(</?u\s*>|<img\s+src="([^"]+)"\s+width="([0-9]+)"\s*/?>)markup",
        QRegularExpression::CaseInsensitiveOption);
    struct Tag {
        QString marker;
        QString original;
        QString imagePath;
        int width;
    };
    QList<Tag> tags;
    QString prefix(QChar(0xE000));
    while (markdown.contains(prefix))
        prefix += QChar(0xE000);
    QString prepared;
    auto matches = supported.globalMatch(markdown);
    qsizetype from = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        prepared += markdown.mid(from, match.capturedStart() - from);
        const auto marker = prefix + QString::number(tags.size()) + QChar(0xE001);
        auto imagePath = match.captured(1);
        imagePath.replace("&quot;", "\"").replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
        tags.append({marker, match.captured(), imagePath, match.captured(2).toInt()});
        prepared += marker;
        from = match.capturedEnd();
    }
    prepared += markdown.mid(from);
    doc.setMarkdown(prepared, QTextDocument::MarkdownDialectGitHub);
    QList<Tag> closingTags;
    for (auto it = tags.crbegin(); it != tags.crend(); ++it) {
        auto cursor = doc.find(it->marker);
        if (cursor.isNull())
            continue;
        const auto format = cursor.charFormat();
        if (cursor.blockFormat().hasProperty(QTextFormat::BlockCodeFence) || format.fontFixedPitch()) {
            cursor.insertText(it->original, format);
            continue;
        }
        if (!it->imagePath.isEmpty()) {
            QTextImageFormat image;
            image.setName(it->imagePath);
            if (it->width > 0)
                image.setWidth(it->width);
            cursor.insertImage(image);
        } else if (it->original.startsWith("</")) {
            closingTags.append(*it);
        } else if (!closingTags.isEmpty()) {
            auto end = doc.find(closingTags.takeLast().marker);
            end.removeSelectedText();
            cursor.setPosition(end.position(), QTextCursor::KeepAnchor);
            QTextCharFormat underline;
            underline.setFontUnderline(true);
            cursor.mergeCharFormat(underline);
            cursor = doc.find(it->marker);
            cursor.removeSelectedText();
        } else {
            cursor.insertText(it->original, format);
        }
    }
    for (const auto &tag : closingTags) {
        auto cursor = doc.find(tag.marker);
        cursor.insertText(tag.original, cursor.charFormat());
    }
}

QString commentHtml(const QString &markdown)
{
    if (!markdown.contains("<u", Qt::CaseInsensitive) && !markdown.contains("<img", Qt::CaseInsensitive))
        return {};
    QTextDocument doc;
    auto font = QGuiApplication::font();
    font.setPixelSize(13);
    doc.setDefaultFont(font);
    readMarkdown(doc, markdown);
    return doc.toHtml();
}
}

struct Stamp {
    QString path;
    QByteArray revision, prefix;
    size_t count = 0;
    bool created = false;

    static Stamp read(const Task &t, size_t limit = SIZE_MAX)
    {
        Stamp stamp;
        stamp.path = t.relativePath;
        stamp.revision = t.revision;
        const auto meta = t.data["meta"];
        if (!meta || !meta.IsMap())
            return stamp;
        const auto events = meta["history"];
        stamp.count = std::min(items(events), limit);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        for (size_t i = 0; i < stamp.count; ++i) {
            const auto event = events[i];
            hash.addData(QByteArray::fromStdString(YAML::Dump(event)));
            stamp.created |= event.IsMap() && value(event["action"]) == "created";
        }
        stamp.prefix = hash.result();
        return stamp;
    }

    bool matches(const Task &t) const
    {
        if (path != t.relativePath)
            return false;
        if (revision == t.revision)
            return true;
        const auto current = read(t, count);
        return created && count == current.count && prefix == current.prefix;
    }
};

using Fields = QMap<QString, QString>; // Null means an absent key. Values are YAML fragments.
struct Edit {
    Fields before, after;
    QString comment, operation, target, inverse, previous;
    QMap<QString, Stamp> endpoints;
    QMap<QString, QByteArray> images;
    bool planning = false;
};

struct EditHistory {
    QList<Edit> undo, redo;
    Stamp stamp;
    LinkReceipt receipt;
    Edit pending;
    int direction = 0;

    void reserve(int move)
    {
        auto &to = move < 0 ? redo : undo;
        to.reserve(to.size() + 1);
    }
    void publish(Edit edit, int move = 0)
    {
        if (move < 0)
            undo.removeLast();
        else if (move > 0)
            redo.removeLast();
        else
            redo.clear();
        (move < 0 ? redo : undo).append(std::move(edit));
    }
};

// A blocker lives inside links. Preserve unrelated link fields on replay.
static QString fragment(const YAML::Node &data, const QString &key)
{
    const auto fields = key == "blocked_reason" ? data["links"] : data;
    if (!fields || !fields.IsMap())
        return {};
    const auto node = fields[key.toStdString()];
    return node.IsDefined() ? QString::fromStdString(YAML::Dump(node)) : QString();
}

static void assignField(YAML::Node data, const QString &key, const QString &text)
{
    auto fields = key == "blocked_reason" ? data["links"] : data;
    if (text.isNull())
        fields.remove(key.toStdString());
    else
        fields[key.toStdString()] = YAML::Load(text.toStdString());
}

static Edit difference(const YAML::Node &before, const YAML::Node &after, const QStringList &keys)
{
    Edit edit;
    for (const auto &key : keys) {
        const auto a = fragment(before, key), b = fragment(after, key);
        if (a != b || key == "status") {
            edit.before[key] = a;
            edit.after[key] = b;
        }
    }
    return edit;
}

static int locate(const YAML::Node &notes, const QString &id, const QString &legacy = {})
{
    int found = -1;
    for (size_t i = 0; i < items(notes); ++i) {
        const auto note = notes[i];
        if (!note.IsMap() || (id.isEmpty() ? commentReference(note, 0) != legacy : value(note["id"]) != id))
            continue;
        require(found < 0, "Ambiguous comment. Compare the saved discussion before editing.");
        found = int(i);
    }
    return found;
}

std::shared_ptr<EditHistory> CardController::makeHistory()
{
    return std::make_shared<EditHistory>();
}

static void settleLink(EditHistory &history, const Project &fresh);

void CardController::syncHistory(const Task &current)
{
    auto &h = *history;
    if (h.receipt.published) {
        settleLink(h, Project::load(projectPath()));
    } else if (!h.stamp.path.isEmpty() && !h.stamp.matches(current)) {
        h = {};
        captionConflict.clear();
    }
    h.stamp = Stamp::read(current);
}

void CardController::copyDraft(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

bool CardController::discardEdit()
{
    return perform([&] {
        *project = Project::load(projectPath());
        captionConflict.clear();
        fieldChoices.clear();
        const auto current = project->find(task.id);
        if (!current) {
            missing = true;
            *history = {};
            return;
        }
        task = *current;
        syncHistory(task);
        emit reloadRequested();
    });
}

CardController::CardController(std::shared_ptr<Project> project, const Task &task, QObject *parent, std::shared_ptr<EditHistory> session)
    : QObject(parent), project(std::move(project)), task(task), history(session ? session : makeHistory())
{
    try {
        syncHistory(task);
    } catch (const std::exception &error) {
        feedback = QString::fromUtf8(error.what());
    }
    verifyVersion();
}

CardController::~CardController()
{
    for (const auto &relative : staged)
        QFile::remove(project->root.filePath(relative));
}

void CardController::setEditing(bool value)
{
    if (editing == value)
        return;
    editing = value;
    if (!editing)
        QTimer::singleShot(0, this, [this] {
            if (!editing)
                refresh();
        });
}

bool CardController::refresh()
{
    const auto *latest = project->find(task.id);
    if (!latest) {
        *history = {};
        missing = true;
        feedback = "This task was removed from the project index.";
        emit changed();
        return false;
    }
    missing = false;
    if (latest->revision != task.revision) {
        if (editing) {
            staleReview = task.status == "in_review";
            feedback = "This task changed on disk. Your draft is still in the tab.";
            verifyVersion();
            return false;
        }
        syncHistory(*latest);
        task = *latest;
        staleReview = false;
        feedback.clear();
        verifyVersion();
        emit reloadRequested();
        return true;
    }
    verifyVersion();
    return true;
}

void CardController::commit(YAML::Node data, const Task &before, const QStringList &keys,
                            const QString &commentId, const QString &previousBody)
{
    require(!missing, "This task was removed from the project index.");
    require(!history->receipt.published, "Retry the interrupted link change first.");
    require(history->stamp.matches(before), "Task replaced. Copy or discard your input.");
    auto edit = difference(before.data, data, keys);
    if (!commentId.isEmpty()) {
        edit.comment = commentId;
        edit.before["body"] = previousBody;
        edit.after["body"] = value(data["comments"][locate(data["comments"], commentId)]["body"]);
    }
    const bool record = !edit.before.isEmpty();
    if (!record && !keys.isEmpty()) {
        syncHistory(before);
        adopt(before);
        return;
    }
    if (record) {
        for (const auto &path : staged) {
            if (values(before.data["attachments"]).contains(path) || !values(data["attachments"]).contains(path))
                continue;
            QFile file(project->localFile(path));
            require(file.open(QIODevice::ReadOnly), "Cannot read inserted image.");
            edit.images[path] = QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256).toHex();
        }
        history->reserve(0);
    }
    auto result = project->save(before, std::move(data));
    if (record)
        history->publish(std::move(edit));
    else
        history->redo.clear();
    adopt(std::move(result));
}

void CardController::adopt(Task updated)
{
    history->stamp = Stamp::read(updated);
    task = std::move(updated);
    for (auto &stored : project->tasks)
        if (stored.id == task.id) {
            stored = task;
            break;
        }
    emit committed();
}

QUrl CardController::attachmentUrl(const QString &path) const
{
    try {
        return QUrl::fromLocalFile(project->localFile(path));
    } catch (const std::exception &) {
        return {};
    }
}

QVariantMap CardController::illustration(const QString &number, const QString &path) const
{
    const auto reviews = task.data["reviews"];
    for (size_t i = 0; i < items(reviews); ++i) {
        const auto round = reviews[i];
        if (value(round["round"]) != number)
            continue;
        try {
            const auto bytes = project->reviewImage(round, path);
            return {{"source", "data:image/png;base64," + QString::fromLatin1(bytes.toBase64())}};
        } catch (const std::exception &error) {
            return {{"error", QString::fromUtf8(error.what())}};
        }
    }
    return {{"error", "Image unavailable"}};
}

QVariantMap CardController::screenshot(const QString &number, int index) const
{
    const auto reviews = task.data["reviews"];
    for (size_t i = 0; i < items(reviews); ++i) {
        const auto round = reviews[i];
        if (value(round["round"]) != number)
            continue;
        const auto shots = round["screenshots"];
        if (index < 0 || size_t(index) >= items(shots) || !shots[index].IsMap())
            break;
        try {
            const auto bytes = project->reviewImage(round, value(shots[index]["path"]));
            return {{"source", "data:image/png;base64," + QString::fromLatin1(bytes.toBase64())}};
        } catch (const std::exception &error) {
            if (QString::fromUtf8(error.what()) == "Screenshot changed")
                return {{"error", "Screenshot changed"}};
            break;
        }
    }
    return {{"error", "Screenshot unavailable"}};
}

QVariantMap CardController::card() const
{
    const QMap<QString, QString> decisions{{"pending", "Pending"}, {"accepted", "Approved"},
        {"changes_requested", "Changes requested"}, {"superseded", "Superseded"}};
    QVariantList rounds, attachments, comments, history;
    const auto reviews = task.data["reviews"];
    for (auto i = items(reviews); i > 0; --i) {
        const auto round = reviews[i - 1];
        const auto state = value(round["state"]);
        const auto files = round["files"];
        QVariantList resultFiles, screenshots;
        QSet<QString> capturePaths;
        const auto shots = round["screenshots"];
        for (size_t j = 0; j < items(shots); ++j) {
            const auto shot = shots[j];
            const auto path = shot.IsMap() ? value(shot["path"]) : QString();
            capturePaths.insert(path);
            screenshots.append(QVariantMap{{"path", path},
                {"caption", shot.IsMap() ? value(shot["caption"]) : QString()}});
        }
        QMap<QString, QString> manifest;
        if (files.IsDefined() && files.IsMap()) {
            for (const auto &file : files) {
                const auto path = value(file.first);
                manifest.insert(path, value(file.second));
                if (capturePaths.contains(path))
                    continue;
                const auto url = attachmentUrl(path);
                const QFileInfo info(url.toLocalFile());
                resultFiles.append(QVariantMap{{"path", path}, {"name", QFileInfo(path).fileName()},
                    {"size", url.isEmpty() ? QString() : QString::number(qMax(qint64(1), info.size() / 1024)) + " KB"}});
            }
        }
        QString version = value(round["commit"]).left(12);
        if (!manifest.isEmpty()) {
            QCryptographicHash hash(QCryptographicHash::Sha256);
            for (auto it = manifest.cbegin(); it != manifest.cend(); ++it) {
                hash.addData(it.key().toUtf8());
                hash.addData(QByteArrayView("\0", 1));
                hash.addData(it.value().toUtf8());
            }
            if (!screenshots.isEmpty())
                hash.addData(QJsonDocument::fromVariant(screenshots).toJson(QJsonDocument::Compact));
            version = QString::fromLatin1(hash.result().toHex().left(12));
        }
        QVariantList blocks, remaining;
        QStringList checksums;
        for (auto it = manifest.cbegin(); it != manifest.cend(); ++it)
            checksums << it.key() + "\n" + it.value();
        try {
            const auto report = parseReport(round);
            if (!report.legacy)
                version = report.version.left(12);
            if (!report.legacy && report.version != value(round["report_sha256"]))
                throw std::runtime_error("Report changed");
            blocks = report.blocks;
            for (int j = 0; j < screenshots.size(); ++j) {
                if (report.embedded.contains(j))
                    continue;
                auto frame = screenshots[j].toMap();
                frame.insert("shot", j);
                remaining.append(frame);
            }
        } catch (const std::exception &) {
            blocks.append(QVariantMap{{"kind", "plain"}, {"text", value(round["summary"])}});
            blocks.append(QVariantMap{{"kind", "error"}, {"text", "Report changed. Captions are unverified."}});
            for (int j = 0; j < screenshots.size(); ++j) {
                auto frame = screenshots[j].toMap();
                frame.insert("shot", j);
                frame.insert("caption", QString("Screenshot %1").arg(j + 1));
                remaining.append(frame);
            }
        }
        const auto stamp = QDateTime::fromString(value(round["decision_at"]), Qt::ISODate);
        const auto requestStamp = QDateTime::fromString(value(round["requested_at"]), Qt::ISODate);
        rounds.append(QVariantMap{{"number", value(round["round"])}, {"state", state},
            {"decision", decisions.value(state, state)}, {"summary", value(round["summary"])},
            {"note", value(round["note"])}, {"files", resultFiles}, {"screenshots", remaining},
            {"blocks", blocks}, {"checksums", checksums.join("\n\n")}, {"author", actorLabel(value(round["decision_by"]))},
            {"time", stamp.isValid() ? stamp.toLocalTime().toString("dd.MM.yyyy · HH:mm") : QString()},
            {"requestAuthor", actorLabel(value(round["requested_by"]))},
            {"requestTime", requestStamp.isValid() ? requestStamp.toLocalTime().toString("dd.MM.yyyy, HH:mm") : QString()},
            {"version", version}});
    }
    for (const auto &relative : values(task.data["attachments"]) + staged) {
        const auto url = attachmentUrl(relative);
        const QFileInfo file(url.toLocalFile());
        const QFileInfo named(relative);
        const bool image = QStringList{"png", "jpg", "jpeg", "webp", "gif", "bmp", "svg"}.contains(named.suffix().toLower());
        attachments.append(QVariantMap{{"path", relative}, {"label", named.fileName()},
            {"meta", url.isEmpty() ? "File unavailable" : named.suffix().toUpper() + " · "
                + QString::number(qMax(qint64(1), file.size() / 1024)) + " KB"},
            {"preview", image ? url : QUrl()}});
    }
    const auto notes = task.data["comments"];
    if (notes.IsDefined() && notes.IsSequence())
        for (size_t index = 0; index < notes.size(); ++index) {
            const auto note = notes[index];
            if (!note.IsMap())
                continue;
            const auto actor = value(note["actor"]);
            const auto body = value(note["body"]);
            const auto at = QDateTime::fromString(value(note["at"]), Qt::ISODate).toLocalTime();
            comments.append(QVariantMap{{"actor", actor.isEmpty() ? "Unknown" : actorLabel(actor)}, {"owner", actor == "Владелец"}, {"body", body}, {"html", commentHtml(body)},
                {"time", at.toString("dd.MM.yyyy · HH:mm")}, {"ai", actor == "ИИ" || actor == "AI" || actor == "Codex"},
                {"reference", commentReference(note, index)}, {"id", value(note["id"])}, {"replyTo", value(note["reply_to"])}});
        }
    const auto meta = task.data["meta"];
    const auto entries = meta.IsDefined() && meta.IsMap() ? meta["history"] : YAML::Node();
    if (entries.IsDefined() && entries.IsSequence()) {
        const QMap<QString, QString> eventNames{{"created","Task created"}, {"updated","Task updated"},
            {"review_requested","Review requested"}, {"review_accepted","Review approved"},
            {"review_returned","Changes requested"}, {"commented","Comment posted"},
            {"comment_edited","Comment edited"}, {"attached","Attachment added"},
            {"status_changed","Status changed"}, {"blocking_changed","Blockers updated"},
            {"relations_changed","Links updated"}, {"relation_removed","Link to deleted task removed"}};
        for (auto i = entries.size(); i > 0; --i) {
            const auto entry = entries[i - 1];
            const auto at = QDateTime::fromString(value(entry["at"]), Qt::ISODate).toLocalTime();
            const auto action = value(entry["action"]);
            history.append(QVariantMap{{"event", eventNames.value(action, action)}, {"time", at.toString("dd.MM.yyyy · HH:mm")},
                {"actor", actorLabel(value(entry["actor"]))}});
        }
    }
    const auto getRelations = [&](const QStringList &ids) {
        QVariantList relations;
        for (const auto &id : ids) {
            if (const auto *related = project->find(id)) {
                const auto state = project->visibleStatus(*related);
                relations.append(QVariantMap{{"id", id}, {"caption", related->caption},
                    {"state", statusLabel(state)}, {"stateId", state},
                    {"executor", value(related->data["assignment"] && related->data["assignment"].IsMap()
                        ? related->data["assignment"]["executor"] : YAML::Node())},
                    {"result", value(related->data["assignment"] && related->data["assignment"].IsMap()
                        ? related->data["assignment"]["result"] : YAML::Node())}});
            } else {
                relations.append(QVariantMap{{"id", id}, {"caption", "Task missing"}, {"missing", true}});
            }
        }
        return relations;
    };
    const auto links = task.data["links"];
    const auto relations = project->linkIndex().value(task.id);
    const auto blockedReason = links.IsDefined() && links.IsMap() ? value(links["blocked_reason"]) : QString();
    QVariantList relationChoices;
    for (const auto &candidate : project->tasks)
        if (candidate.id != task.id)
            relationChoices.append(QVariantMap{{"id", candidate.id}, {"label", candidate.id + " · " + candidate.caption}});
    const auto date = task.due.toString("dd.MM.yyyy");
    return {{"canUndo", !this->history->undo.isEmpty()}, {"canRedo", !this->history->redo.isEmpty()}, {"id", task.id}, {"project", project->name}, {"caption", task.caption},
        {"status", statusLabel(project->visibleStatus(task))}, {"statusId", project->visibleStatus(task)},
        {"savedStatus", task.status}, {"staleReview", staleReview}, {"captionConflict", captionConflict},
        {"due", task.due.toString(Qt::ISODate)},
        {"dateLabel", date}, {"type", value(task.data["type"])}, {"taskTypes", taskTypes()},
        {"revision", QString::fromLatin1(task.revision)}, {"tags", task.tags}, {"level", value(task.data["level"])},
        {"rounds", rounds}, {"attachments", attachments},
        {"comments", comments}, {"history", history}, {"subtasks", getRelations(relations.children)}, {"depends", getRelations(relations.dependsOn)}, {"blocked", getRelations(relations.blocks)},
        {"parents", getRelations(relations.parents)}, {"relationChoices", relationChoices}, {"blockedReason", blockedReason},
        {"blockingReasons", project->blockingReasons(task)}, {"missing", missing},
        {"root", QUrl::fromLocalFile(project->root.absolutePath() + '/')}, {"invalidVersion", invalidVersion}};
}

static QString membership(const Project &project, const QString &id, const QString &op, const QString &other)
{
    const auto links = project.linkIndex();
    if (op == "parent" || op.endsWith("_child")) {
        const auto parents = links.value(op == "parent" ? id : other).parents;
        if (parents.size() > 1)
            throw std::runtime_error(("Resolve conflicting parents via CLI parent: " + parents.join(", ")).toStdString());
        return parents.value(0);
    }
    const auto row = links.value(id);
    return (op.endsWith("_block") ? row.blocks : row.dependsOn).contains(other) ? other : QString();
}

static void settleLink(EditHistory &h, const Project &fresh)
{
    if (!h.receipt.published)
        return;
    for (auto it = h.pending.endpoints.begin(); it != h.pending.endpoints.end(); ++it) {
        const auto endpoint = fresh.find(it.key());
        require(endpoint && endpoint->revision == h.receipt.written.value(it->path, it->revision),
                "Link recovery is uncertain. Compare the affected tasks before continuing.");
        it.value() = Stamp::read(*endpoint);
    }
    h.publish(std::move(h.pending), h.direction);
    h.receipt = {};
}

static void writeLink(EditHistory &h, Project &project, const QString &id, Edit edit, int move)
{
    LinkReceipt receipt;
    const auto op = move < 0 ? edit.inverse : edit.operation;
    const auto target = move < 0 ? edit.previous : edit.target;
    for (auto it = edit.endpoints.cbegin(); it != edit.endpoints.cend(); ++it)
        receipt.expected[it.key()] = it->revision;
    h.reserve(move);
    h.pending = std::move(edit);
    h.direction = move;
    h.receipt = receipt;
    project.editRelation(id, receipt.expected.value(id), op, target, "Владелец", &h.receipt);
    project = Project::load(project.root.absolutePath());
    settleLink(h, project);
}

bool CardController::editRelation(const QString &operation, const QString &other)
{
    return perform([&] {
        auto fresh = Project::load(projectPath());
        fresh.localWriteObserver = project->localWriteObserver;
        if (history->receipt.published) {
            settleLink(*history, fresh);
        } else {
            Edit edit;
            edit.operation = operation;
            edit.target = other;
            const auto old = membership(*project, task.id, operation, other);
            const bool parent = operation == "parent";
            const bool add = operation.startsWith("add_");
            const auto next = parent ? other : add ? (operation.endsWith("_child") ? task.id : other) : QString();
            const auto current = membership(fresh, task.id, operation, other);
            if (current != next) {
                if (current != old)
                    throw std::runtime_error(("Link changed. Saved: " + current + " · Proposed: " + next).toStdString());
                edit.before["link"] = old;
                edit.after["link"] = next;
                edit.inverse = parent ? operation : (add ? "remove_" : "add_") + operation.section('_', 1);
                edit.previous = parent ? old : other;
                for (const auto &id : {task.id, other, old}) {
                    if (id.isEmpty())
                        continue;
                    const auto prior = project->find(id);
                    const auto now = fresh.find(id);
                    require(prior && now && Stamp::read(*prior).matches(*now), "Link endpoint changed. Reload first.");
                    edit.endpoints[id] = Stamp::read(*now);
                }
                writeLink(*history, fresh, task.id, edit, 0);
            }
        }
        require(fresh.find(task.id), "Task no longer available.");
        *project = std::move(fresh);
        adopt(*project->find(task.id));
        emit reloadRequested();
    }, "Links saved");
}

bool CardController::resolveReplay(const QString &choice)
{
    if (!captionConflict.value("replay").toBool())
        return false;
    const bool redo = captionConflict.value("redo").toBool();
    auto &stack = redo ? history->redo : history->undo;
    if (stack.isEmpty())
        return false;
    if (choice == "disk") {
        stack.removeLast();
        captionConflict.clear();
        return discardEdit();
    }
    acceptingReplay = true;
    const bool ok = replay(redo);
    acceptingReplay = false;
    return ok;
}

bool CardController::replay(bool redo)
{
    return perform([&] {
        auto &h = *history;
        auto fresh = Project::load(projectPath());
        fresh.localWriteObserver = project->localWriteObserver;
        if (h.receipt.published) {
            settleLink(h, fresh);
            *project = std::move(fresh);
            adopt(*project->find(task.id));
            emit reloadRequested();
            return;
        }
        const auto current = fresh.find(task.id);
        if (!current || !h.stamp.matches(*current)) {
            h = {};
            require(false, "Task removed or replaced. History cleared.");
        }
        auto &stack = redo ? h.redo : h.undo;
        require(!stack.isEmpty(), "No more edits.");
        auto edit = stack.last();
        const int move = redo ? 1 : -1;
        auto &from = redo ? edit.before : edit.after;
        auto &to = redo ? edit.after : edit.before;
        const auto compare = [&](const QString &key, const QString &actual) {
            if (actual != from.value(key) && actual != to.value(key)) {
                if (acceptingReplay && captionConflict.value("field") == key && captionConflict.value("saved") == actual) {
                    from[key] = actual;
                } else {
                    if (key == "link" || key == "status")
                        throw std::runtime_error((key + " changed. Saved: " + actual + " · Proposed: " + to[key]).toStdString());
                    captionConflict = {{"field", key}, {"label", key}, {"saved", actual}, {"draft", to[key]},
                                       {"replay", true}, {"redo", redo}};
                    require(false, "Compare the saved value with the proposed edit.");
                }
            }
            return actual != to[key];
        };
        const auto needed = [&](bool changed) {
            if (!changed) {
                captionConflict.clear();
                stack.removeLast();
                require(false, "Already changed on disk. Skipped this step.");
            }
        };
        h.reserve(move);
        if (!edit.operation.isEmpty()) {
            for (auto it = edit.endpoints.begin(); it != edit.endpoints.end(); ++it) {
                const auto endpoint = fresh.find(it.key());
                if (!endpoint || !it->matches(*endpoint)) {
                    stack.removeLast();
                    require(false, "Linked task replaced. Skipped this step.");
                }
                it.value() = Stamp::read(*endpoint);
            }
            needed(compare("link", membership(fresh, task.id, edit.operation, edit.target)));
            writeLink(h, fresh, task.id, edit, move);
            *project = std::move(fresh);
            adopt(*project->find(task.id));
        } else {
            Task updated;
            if (edit.planning) {
                if (current->status != "planned" && current->status != "backlog") {
                    for (auto *list : {&h.undo, &h.redo})
                        list->removeIf([](const Edit &e) { return e.planning; });
                    require(false, "Task left planning. Planning steps retired.");
                }
                needed(compare("status", current->status));
                updated = fresh.changeStatus(*current, to["status"], {}, "Владелец");
            } else {
                auto data = YAML::Clone(current->data);
                if (!edit.comment.isEmpty()) {
                    const int index = locate(data["comments"], edit.comment);
                    if (index < 0) {
                        for (auto *list : {&h.undo, &h.redo})
                            list->removeIf([&](const Edit &e) { return e.comment == edit.comment; });
                        require(false, "Comment removed. Skipped comment edits.");
                    }
                    auto entry = data["comments"][index];
                    require(value(entry["actor"]) == "Владелец", "Comment ownership changed.");
                    needed(compare("body", value(entry["body"])));
                    entry["body"] = to["body"].toStdString();
                    entry["edited_at"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
                    recordEvent(data, "comment_edited", edit.comment);
                } else {
                    bool changed = false;
                    for (const auto &key : to.keys()) {
                        if (compare(key, fragment(current->data, key))) {
                            assignField(data, key, to[key]);
                            changed = true;
                        } else if (key != "status") {
                            // An externally satisfied field must not become our inverse.
                            from.remove(key);
                            to.remove(key);
                        }
                    }
                    needed(changed);
                    recordEvent(data, "updated");
                }
                updated = fresh.replayFields(*current, data, to.contains("type") && to["type"].isNull(), edit.images, redo);
            }
            h.publish(std::move(edit), move);
            adopt(updated);
        }
        captionConflict.clear();
        emit reloadRequested();
    }, redo ? "Redone" : "Undone");
}

QVariantMap CardController::prepareDeletion()
{
    try {
        const auto plan = project->planDeletion(task.id, task.revision);
        return {{"caption", plan.caption}, {"commit", plan.commit}, {"files", plan.files},
            {"token", plan.token}, {"blockingTask", plan.blockingTask}, {"error", plan.error}};
    } catch (const std::exception &error) {
        return {{"error", QString::fromUtf8(error.what())}};
    }
}

bool CardController::confirmDeletion(const QString &token)
{
    const auto ok = perform([&] {
        project->deleteTask(task.id, task.revision, token);
        *project = Project::load(projectPath());
        missing = true;
        emit committed();
    });
    if (ok)
        emit removed();
    return ok;
}

bool CardController::perform(const std::function<void()> &action, const QString &success)
{
    QScopedValueRollback observer(project->localWriteObserver, Project::LocalWriteObserver(
        [this](const Task &before, const Task *after) { emit localWrite(before, after); }));
    try {
        action();
        feedback = success;
    } catch (const std::exception &error) {
        feedback = QString::fromUtf8(error.what());
        emit changed();
        return false;
    }
    emit changed();
    return true;
}

bool CardController::load(QQuickTextDocument *editor)
{
    return perform([&] {
        auto &doc = document(editor);
        doc.setBaseUrl(QUrl::fromLocalFile(project->root.absolutePath() + '/'));
        for (const auto &relative : values(task.data["attachments"])) {
            const auto image = QImage(attachmentUrl(relative).toLocalFile());
            if (!image.isNull())
                doc.addResource(QTextDocument::ImageResource, QUrl(relative), image);
        }
        readMarkdown(doc, task.description);
        doc.setModified(false);
    });
}

bool CardController::paste(QQuickTextDocument *editor, int position)
{
    return perform([&] {
        const auto *mime = QGuiApplication::clipboard()->mimeData();
        require(mime, "The clipboard is empty.");
        if (mime->hasImage()) {
            insertImage(editor, position, qvariant_cast<QImage>(mime->imageData()));
            return;
        }
        auto cursor = cursorAt(document(editor), position);
        if (mime->hasHtml() && !mime->html().trimmed().isEmpty()) {
            cursor.insertHtml(mime->html());
            return;
        }
        const auto plain = mime->text();
        require(!plain.isEmpty(), "The clipboard has no text or image.");
        if (!plain.contains('\t')) {
            cursor.insertText(plain);
            return;
        }
        const auto lines = plain.trimmed().split('\n');
        auto html = QString("<table>");
        int row = 0;
        for (const auto &line : lines) {
            html += "<tr>";
            const QString tag = row++ == 0 ? "th" : "td";
            for (const auto &value : line.split('\t'))
                html += '<' + tag + '>' + value.trimmed().toHtmlEscaped() + "</" + tag + '>';
            html += "</tr>";
        }
        cursor.insertHtml(html + "</table>");
    });
}

void CardController::insertImage(QQuickTextDocument *editor, int position, const QImage &image)
{
    require(!image.isNull(), "Could not read the image.");
    const auto relative = attachmentPath("image.png");
    auto &doc = document(editor);
    QSaveFile file(project->root.filePath(relative));
    require(file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit(),
            "Could not save the image.");
    staged.append(relative);
    doc.addResource(QTextDocument::ImageResource, QUrl(relative), image);
    QTextImageFormat format;
    format.setName(relative);
    auto cursor = cursorAt(doc, position);
    cursor.insertImage(format);
}

QString CardController::attachmentPath(const QString &filename) const
{
    project->localFile("ergasis");
    const auto directory = "ergasis/" + QFileInfo(task.relativePath).completeBaseName();
    require(project->root.mkpath(directory), "Could not create the attachments folder.");
    project->localFile(directory);
    return directory + '/' + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + '-' + QFileInfo(filename).fileName();
}

bool CardController::attachFile(const QUrl &url)
{
    return perform([&] {
        require(url.isLocalFile(), "Select a local file.");
        const QFileInfo selected(url.toLocalFile());
        require(selected.isFile(), "Select a file.");
        const auto inside = project->root.relativeFilePath(selected.canonicalFilePath());
        if (!QDir::isAbsolutePath(inside) && !inside.startsWith("../")) {
            project->localFile(inside);
            if (!values(task.data["attachments"]).contains(inside)) {
                auto data = YAML::Clone(task.data);
                data["attachments"].push_back(inside.toStdString());
                recordEvent(data, "attached", inside);
                commit(data, task);
            }
            return;
        }
        QFile input(selected.absoluteFilePath());
        require(input.open(QIODevice::ReadOnly), "Could not open the attachment.");
        const auto relative = attachmentPath(url.toLocalFile());
        QSaveFile target(project->root.filePath(relative));
        require(target.open(QIODevice::WriteOnly), "Could not create the attachment.");
        while (!input.atEnd()) {
            const auto chunk = input.read(65536);
            require(!chunk.isEmpty() && target.write(chunk) == chunk.size(), "Could not copy the attachment.");
        }
        require(target.commit(), "Could not save the attachment.");
        try {
            auto data = YAML::Clone(task.data);
            data["attachments"].push_back(relative.toStdString());
            recordEvent(data, "attached", QFileInfo(url.toLocalFile()).fileName());
            commit(data, task);
        } catch (...) {
            QFile::remove(project->root.filePath(relative));
            throw;
        }
    }, "Attachment added");
}

bool CardController::addImage(QQuickTextDocument *editor, int position, const QUrl &url)
{
    return perform([&] {
        require(url.isLocalFile(), "Select a local file.");
        insertImage(editor, position, QImage(url.toLocalFile()));
    });
}

bool CardController::format(QQuickTextDocument *editor, int start, int end, const QString &style)
{
    return perform([&] {
        auto &doc = document(editor);
        auto cursor = cursorAt(doc, qMin(start, end));
        cursor.setPosition(qBound(0, qMax(start, end), doc.characterCount() - 1), QTextCursor::KeepAnchor);
        if (style == "list") {
            cursor.createList(QTextListFormat::ListDisc);
            return;
        }
        if (style == "checklist") {
            if (!cursor.currentList())
                cursor.createList(QTextListFormat::ListDisc);
            auto block = cursor.blockFormat();
            block.setMarker(block.marker() == QTextBlockFormat::MarkerType::Unchecked
                ? QTextBlockFormat::MarkerType::Checked : QTextBlockFormat::MarkerType::Unchecked);
            cursor.setBlockFormat(block);
            return;
        }
        if (style == "table") {
            if (!cursor.currentTable())
                cursor.insertTable(2, 2);
            return;
        }
        require(cursor.hasSelection(), "Select text to format.");
        const auto current = cursor.charFormat();
        QTextCharFormat fmt;
        if (style == "bold")
            fmt.setFontWeight(current.fontWeight() == QFont::Bold ? QFont::Normal : QFont::Bold);
        if (style == "italic")
            fmt.setFontItalic(!current.fontItalic());
        if (style == "underline")
            fmt.setFontUnderline(!current.fontUnderline());
        if (style == "strike")
            fmt.setFontStrikeOut(!current.fontStrikeOut());
        cursor.mergeCharFormat(fmt);
    });
}

bool CardController::transformImage(QQuickTextDocument *editor, int position, int width, int direction)
{
    return perform([&] {
        auto &doc = document(editor);
        auto cursor = cursorAt(doc, position);
        if (!cursor.atEnd())
            cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        auto format = cursor.charFormat();
        if (!format.isImageFormat()) {
            cursor = cursorAt(doc, position);
            cursor.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
            format = cursor.charFormat();
        }
        require(cursor.hasSelection() && format.isImageFormat(), "Place the cursor next to the image.");
        auto image = format.toImageFormat();
        if (direction == 0) {
            require(width >= 24 && width <= 4096, "Image width must be between 24 and 4096 px.");
            image.setWidth(width);
            image.clearProperty(QTextFormat::ImageHeight);
            cursor.setCharFormat(image);
        } else {
            const auto offset = direction < 0 ? cursor.selectionStart() - 1 : cursor.selectionEnd();
            require(offset >= 0 && offset < doc.characterCount() - 1, "The image is already at the edge of the text.");
            cursor.beginEditBlock();
            const auto start = cursor.selectionStart();
            cursor.removeSelectedText();
            cursor.setPosition(direction < 0 ? start - 1 : start + 1);
            cursor.insertImage(image);
            cursor.endEditBlock();
        }
    });
}

void CardController::includeImages(YAML::Node &data, const QString &markdown) const
{
    for (const auto &relative : staged)
        if (markdown.contains(relative))
            data["attachments"].push_back(relative.toStdString());
}

void CardController::forgetSavedImages()
{
    for (const auto &relative : values(task.data["attachments"]))
        staged.removeAll(relative);
}

bool CardController::save(QQuickTextDocument *editor, const QString &caption, const QString &due,
                          const QString &resolution, const QString &comparedValue, const QString &field)
{
    return perform([&] {
        const auto title = caption.trimmed();
        require(!title.isEmpty(), "Enter a task title.");
        require(due.isEmpty() || QDate::fromString(due, Qt::ISODate).isValid(), "Use the YYYY-MM-DD date format.");
        auto &doc = document(editor);
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest && latest->relativePath == task.relativePath, "The task is no longer available at its previous path.");
        require(history->stamp.matches(*latest), "Task replaced. Copy or discard your input.");
        const bool editedTitle = title != task.caption;
        const auto previousDue = task.due.toString(Qt::ISODate);
        const auto latestDue = latest->due.toString(Qt::ISODate);
        const bool editedDue = due != previousDue;
        const auto originalDescription = task.description;
        const bool editedDescription = doc.isModified();
        const auto markdown = editedDescription ? editorMarkdown(doc) : QString();
        const auto applyField = [&](const QString &key, const QString &label, const QString &previous,
                                    const QString &saved, const QString &draft, bool edited) {
            const bool explicitChoice = !resolution.isEmpty() && (field == key || (field.isEmpty() && key == "caption"));
            if (explicitChoice && comparedValue == saved)
                fieldChoices[key] = {saved, resolution};
            const auto choice = fieldChoices.value(key);
            const bool conflicting = edited && saved != previous && saved != draft;
            if ((explicitChoice && comparedValue != saved) || (conflicting && (!fieldChoices.contains(key) || choice.first != saved))) {
                fieldChoices.remove(key);
                captionConflict = {{"field", key}, {"label", label}, {"saved", saved}, {"draft", draft}};
                require(false, "The saved value changed. Compare it with your draft.");
            }
            return edited && (!conflicting || choice.second != "disk");
        };
        const bool writeTitle = applyField("caption", "Title", task.caption, latest->caption, title, editedTitle);
        const bool writeDue = applyField("due", "Due date", previousDue, latestDue, due, editedDue);
        const bool writeDescription = applyField("description", "Description", task.description, latest->description, markdown, editedDescription);
        auto data = YAML::Clone(latest->data);
        if (writeTitle)
            data["caption"] = title.toStdString();
        if (writeDescription) {
            data["description"] = markdown.toStdString();
            includeImages(data, markdown);
        }
        if (writeDue) {
            if (due.isEmpty())
                data.remove("due_date");
            else
                data["due_date"] = due.toStdString();
        }
        recordEvent(data, "updated");
        commit(data, *latest, {"caption", "due_date", "description"});
        doc.setModified(false);
        captionConflict.clear();
        fieldChoices.clear();
        staleReview = false;
        forgetSavedImages();
        verifyVersion();
        if (task.description != (editedDescription ? markdown : originalDescription))
            emit reloadRequested();
    });
}

bool CardController::loadComment(QQuickTextDocument *editor, const QString &reference)
{
    return perform([&] {
        const auto notes = task.data["comments"];
        const auto note = notes[commentIndex(notes, reference)];
        require(value(note["actor"]) == "Владелец", "You can edit only your own comments.");
        auto &doc = document(editor);
        doc.setBaseUrl(QUrl::fromLocalFile(project->root.absolutePath() + '/'));
        readMarkdown(doc, value(note["body"]));
        doc.setModified(false);
        commentRef = reference;
    });
}

bool CardController::post(QQuickTextDocument *editor, const QString &reference, bool edit,
                          const QString &choice, const QString &compared)
{
    return perform([&] {
        auto &doc = document(editor);
        auto markdown = editorMarkdown(doc);
        require(!markdown.trimmed().isEmpty(), "Enter a comment.");
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest && history->stamp.matches(*latest), "Task changed identity. Copy or discard your input.");
        auto data = YAML::Clone(latest->data);
        auto notes = data["comments"];
        YAML::Node entry;
        const auto now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
        QString previous;
        int index = -1;
        require(!edit || !reference.isEmpty(), "Choose a comment to edit.");
        if (!reference.isEmpty()) {
            const auto old = task.data["comments"];
            const auto base = old[commentIndex(old, reference)];
            const auto id = value(base["id"]);
            const auto legacy = commentReference(base, 0);
            locate(old, id, legacy);
            index = locate(notes, id, legacy);
            require(index >= 0, "This comment was removed or changed. Copy or discard your input.");
            auto original = notes[index];
            previous = value(original["body"]);
            if (edit && (previous != value(base["body"]) || !choice.isEmpty()) && previous != markdown) {
                if (choice.isEmpty() || compared != previous) {
                    captionConflict = {{"field", "comment"}, {"label", "Comment"}, {"saved", previous}, {"draft", markdown}};
                    require(false, "Compare the saved comment with your draft.");
                }
                if (choice == "disk")
                    markdown = previous;
            }
            if (edit)
                require(value(original["actor"]) == "Владелец", "You can edit only your own comments.");
            if (value(original["id"]).isEmpty())
                original["id"] = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
            if (edit)
                entry.reset(original);
            else
                entry["reply_to"] = value(original["id"]).toStdString();
        }
        if (!edit) {
            entry["id"] = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
            entry["actor"] = "Владелец";
            entry["at"] = now;
        } else {
            entry["edited_at"] = now;
        }
        entry["body"] = markdown.toStdString();
        includeImages(data, markdown);
        if (!edit)
            notes.push_back(entry);
        recordEvent(data, edit ? "comment_edited" : "commented", value(entry["id"]));
        if (edit && previous == markdown)
            adopt(*latest);
        else
            commit(data, *latest, {}, edit ? value(entry["id"]) : QString(), previous);
        forgetSavedImages();
        if (edit) {
            captionConflict.clear();
            commentRef = commentReference(task.data["comments"][index], index);
            doc.setModified(false);
        } else {
            doc.clear();
            commentRef.clear();
        }
        emit reloadRequested();
    }, edit ? "Comment saved" : "Comment posted");
}

bool CardController::editMetadata(const QString &type, const QStringList &tags, const QString &level,
                                  const QString &expectedRevision)
{
    return perform([&] {
        require(expectedRevision.toLatin1() == task.revision, "This task changed. Reopen its properties to edit the latest version.");
        auto data = YAML::Clone(task.data);
        if (type != value(task.data["type"])) {
            require(taskTypes().contains(type), "Select a valid task type.");
            data["type"] = type.toStdString();
        }
        YAML::Node normalized(YAML::NodeType::Sequence);
        QStringList seen;
        for (const auto &entry : tags) {
            const auto tag = entry.trimmed();
            if (!tag.isEmpty() && !seen.contains(tag)) {
                normalized.push_back(tag.toStdString());
                seen.append(tag);
            }
        }
        if (seen != task.tags)
            data["tags"] = normalized;
        if (level != value(task.data["level"])) {
            if (level.trimmed().isEmpty())
                data.remove("level");
            else
                data["level"] = level.trimmed().toStdString();
        }
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest, "Task removed.");
        const auto edit = difference(task.data, data, {"level", "tags", "type"});
        auto merged = YAML::Clone(latest->data);
        for (const auto &key : edit.before.keys()) {
            const auto current = fragment(latest->data, key);
            if (current != edit.before[key] && current != edit.after[key])
                throw std::runtime_error((key + " changed. Saved: " + current + " · Draft: " + edit.after[key]).toStdString());
            assignField(merged, key, edit.after[key]);
        }
        recordEvent(merged, "updated");
        commit(merged, *latest, {"level", "tags", "type"});
        emit reloadRequested();
    }, "Task properties saved");
}

bool CardController::changeStatus(const QString &target)
{
    return perform([&] {
        QString branch;
        if (target == "in_progress") {
            QProcess git;
            git.setWorkingDirectory(projectPath());
            git.start("git", {"branch", "--show-current"});
            if (git.waitForFinished(4000) && git.exitCode() == 0)
                branch = QString::fromUtf8(git.readAllStandardOutput()).trimmed();
        }
        Edit edit;
        edit.planning = target == "planned" || target == "backlog";
        edit.before["status"] = task.status;
        edit.after["status"] = target;
        history->reserve(0);
        const auto fresh = Project::load(projectPath());
        const auto current = fresh.find(task.id);
        require(current && history->stamp.matches(*current), "Task replaced. Reload first.");
        if (current->status == target) {
            adopt(*current);
            emit reloadRequested();
            return;
        }
        require(current->status == task.status, "Status changed. Check the current task.");
        auto updated = project->changeStatus(*current, target, branch, "Владелец");
        if (edit.planning)
            history->publish(std::move(edit));
        else {
            history->undo.removeIf([](const Edit &entry) { return entry.planning; });
            history->redo.clear();
        }
        adopt(updated);
        verifyVersion();
        emit reloadRequested();
    }, "Status saved");
}

bool CardController::setBlockedReason(const QString &reason)
{
    return perform([&] {
        const auto fresh = Project::load(projectPath());
        const auto current = fresh.find(task.id);
        require(current && history->stamp.matches(*current), "Task replaced. Check the current task.");
        const auto saved = fragment(current->data, "blocked_reason");
        const auto proposed = reason.trimmed();
        const auto reasonText = saved.isNull() ? QString() : value(YAML::Load(saved.toStdString()));
        if (reasonText == proposed && (current->status != "blocked" || !proposed.isEmpty())) {
            adopt(*current);
            return;
        }
        if (current->status != task.status || saved != fragment(task.data, "blocked_reason"))
            throw std::runtime_error(("Blocker changed. Saved: " + reasonText + " · Draft: " + proposed).toStdString());
        history->reserve(0);
        auto updated = project->setBlockedReason(*current, reason, "Владелец");
        history->publish(difference(current->data, updated.data, {"blocked_reason", "status"}));
        adopt(updated);
        verifyVersion();
        emit reloadRequested();
    }, "Blockers updated");
}

void CardController::verifyVersion()
{
    invalidVersion.clear();
    const auto rounds = task.data["reviews"];
    if (!missing && task.status == "in_review" && items(rounds)) {
        auto reasons = project->blockingReasons(task);
        try {
            project->checkReview(rounds[rounds.size() - 1]);
        } catch (const std::exception &error) {
            reasons.append(QString::fromUtf8(error.what()));
        }
        invalidVersion = reasons.join('\n');
    }
    emit changed();
}

YAML::Node CardController::pendingReview(const Task &candidate, const QString &expectedRound) const
{
    require(candidate.status == "in_review", "This review round is already closed.");
    const auto rounds = candidate.data["reviews"];
    require(items(rounds) > 0, "No review round exists.");
    const auto round = rounds[rounds.size() - 1];
    require(value(round["state"]) == "pending", "This review round is already closed.");
    require(!expectedRound.isEmpty() && value(round["round"]) == expectedRound,
            "This round changed. Reload the task before deciding.");
    return round;
}

void CardController::requireCurrentReview(const Project &fresh)
{
    const auto *latest = fresh.find(task.id);
    require(latest && latest->relativePath == task.relativePath, "The task is no longer available at its previous path.");
    if (latest->revision != task.revision) {
        staleReview = true;
        require(false, "This task changed. Reload it before deciding. Your note is still in the field.");
    }
}

bool CardController::reloadReview()
{
    return perform([&] {
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest, "This task was removed from the project index.");
        task = *latest;
        staleReview = false;
        verifyVersion();
        emit reloadRequested();
    }, "Task reloaded. Check the current round and your note.");
}

bool CardController::decide(const QString &expectedRound, bool accept, const QString &note)
{
    const bool ok = perform([&] {
        require(accept || !note.trimmed().isEmpty(), "Add a review note before requesting changes.");
        const auto fresh = Project::load(projectPath());
        requireCurrentReview(fresh);
        adopt(project->decideReview(task, expectedRound, accept, note));
    }, accept ? "Round approved" : "Changes requested");
    verifyVersion();
    return ok;
}

void CardController::openReviewFile(const QString &expectedRound, const QString &path)
{
    perform([&] {
        require(!path.isEmpty(), "Select a result file.");
        const auto fresh = Project::load(projectPath());
        requireCurrentReview(fresh);
        const auto verified = fresh.checkReview(pendingReview(task, expectedRound), path);
        require(QDesktopServices::openUrl(QUrl::fromLocalFile(verified)), "Could not open the result file.");
    });
}

void CardController::openFile(const QString &path)
{
    perform([&] {
        require(QDesktopServices::openUrl(QUrl::fromLocalFile(project->localFile(path))), "Could not open the file.");
    });
}
