#include "card.hpp"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFile>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QLocale>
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

QTextDocument &document(QQuickTextDocument *editor)
{
    require(editor && editor->textDocument(), "Редактор ещё не открыт.");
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
            "Комментарий изменился. Перечитайте его перед сохранением.");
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

CardController::CardController(std::shared_ptr<Project> project, const Task &task, QObject *parent)
    : QObject(parent), project(std::move(project)), task(task)
{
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
        missing = true;
        feedback = "Задача удалена из индекса проекта.";
        emit changed();
        return false;
    }
    missing = false;
    if (latest->revision != task.revision) {
        if (editing) {
            staleReview = task.status == "in_review";
            feedback = "Задача изменилась на диске. Ваш черновик сохранён во вкладке.";
            verifyVersion();
            return false;
        }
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

void CardController::commit(YAML::Node data, const Task &before)
{
    require(!missing, "Задача удалена из индекса проекта.");
    adopt(project->save(before, std::move(data)));
}

void CardController::adopt(Task updated)
{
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

QVariantMap CardController::card() const
{
    const QMap<QString, QString> decisions{{"pending", "Ожидает решения"}, {"accepted", "Принято"},
        {"changes_requested", "Возвращено"}, {"superseded", "Заменён"}};
    QVariantList rounds, attachments, comments, history;
    const auto reviews = task.data["reviews"];
    for (auto i = items(reviews); i > 0; --i) {
        const auto round = reviews[i - 1];
        const auto state = value(round["state"]);
        const auto files = round["files"];
        QVariantList resultFiles;
        QMap<QString, QString> manifest;
        if (files.IsDefined() && files.IsMap()) {
            for (const auto &file : files) {
                const auto path = value(file.first);
                manifest.insert(path, value(file.second));
                resultFiles.append(QVariantMap{{"path", path}, {"name", QFileInfo(path).fileName()}});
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
            version = QString::fromLatin1(hash.result().toHex().left(12));
        }
        const auto stamp = QDateTime::fromString(value(round["decision_at"]), Qt::ISODate);
        rounds.append(QVariantMap{{"number", value(round["round"])}, {"state", state},
            {"decision", decisions.value(state, state)}, {"summary", value(round["summary"])},
            {"note", value(round["note"])}, {"files", resultFiles}, {"author", value(round["decision_by"])},
            {"time", stamp.isValid() ? stamp.toLocalTime().toString("dd.MM · HH:mm") : QString()},
            {"version", version}});
    }
    for (const auto &relative : values(task.data["attachments"]) + staged) {
        const auto url = attachmentUrl(relative);
        const QFileInfo file(url.toLocalFile());
        const QFileInfo named(relative);
        const bool image = QStringList{"png", "jpg", "jpeg", "webp", "gif", "bmp", "svg"}.contains(named.suffix().toLower());
        attachments.append(QVariantMap{{"path", relative}, {"label", named.fileName()},
            {"meta", url.isEmpty() ? "Файл недоступен" : named.suffix().toUpper() + " · "
                + QString::number(qMax(qint64(1), file.size() / 1024)) + " КБ"},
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
            comments.append(QVariantMap{{"actor", actor}, {"body", body}, {"html", commentHtml(body)},
                {"time", at.toString("dd.MM · HH:mm")}, {"ai", actor != "Владелец"},
                {"reference", commentReference(note, index)}, {"id", value(note["id"])}, {"replyTo", value(note["reply_to"])}});
        }
    const auto meta = task.data["meta"];
    const auto entries = meta.IsDefined() && meta.IsMap() ? meta["history"] : YAML::Node();
    if (entries.IsDefined() && entries.IsSequence()) {
        const QMap<QString, QString> eventNames{{"created","Задача создана"}, {"updated","Карточка изменена"},
            {"review_requested","Отправлена на ревью"}, {"review_accepted","Результат принят"},
            {"review_returned","Возвращена в работу"}, {"commented","Добавлен комментарий"},
            {"relations_changed","Связи изменены"}, {"relation_removed","Связь с удалённой задачей снята"}};
        for (auto i = entries.size(); i > 0; --i) {
            const auto entry = entries[i - 1];
            const auto at = QDateTime::fromString(value(entry["at"]), Qt::ISODate).toLocalTime();
            const auto action = value(entry["action"]);
            history.append(QVariantMap{{"event", eventNames.value(action, action)}, {"time", at.toString("dd.MM · HH:mm")},
                {"actor", value(entry["actor"])}});
        }
    }
    const auto getRelations = [&](const QStringList &ids) {
        QVariantList relations;
        for (const auto &id : ids) {
            if (const auto *related = project->find(id))
                relations.append(QVariantMap{{"id", id}, {"caption", related->caption},
                    {"state", statusLabel(project->visibleStatus(*related))},
                    {"executor", value(related->data["assignment"] && related->data["assignment"].IsMap()
                        ? related->data["assignment"]["executor"] : YAML::Node())},
                    {"result", value(related->data["assignment"] && related->data["assignment"].IsMap()
                        ? related->data["assignment"]["result"] : YAML::Node())}});
            else
                relations.append(QVariantMap{{"id", id}, {"caption", "Задача отсутствует"}, {"missing", true}});
        }
        return relations;
    };
    const auto links = task.data["links"];
    QStringList subtasks, depends, blocks, parents;
    QString blockedReason;
    if (links.IsDefined() && links.IsMap()) {
        subtasks = values(links["children"]);
        for (const auto &id : values(links["subtasks"]))
            if (!subtasks.contains(id))
                subtasks.append(id);
        depends = values(links["depends_on"]);
        blocks = values(links["blocks"]);
        blockedReason = value(links["blocked_reason"]);
        if (const auto parent = value(links["parent"]); !parent.isEmpty())
            parents.append(parent);
    }
    for (const auto &candidate : project->tasks) {
        const auto refs = candidate.data["links"];
        if (!refs.IsDefined() || !refs.IsMap())
            continue;
        if (value(refs["parent"]) == task.id && !subtasks.contains(candidate.id))
            subtasks.append(candidate.id);
        if ((values(refs["subtasks"]).contains(task.id) || values(refs["children"]).contains(task.id))
                && !parents.contains(candidate.id))
            parents.append(candidate.id);
        if (values(refs["depends_on"]).contains(task.id) && !blocks.contains(candidate.id))
            blocks.append(candidate.id);
        if (values(refs["blocks"]).contains(task.id) && !depends.contains(candidate.id))
            depends.append(candidate.id);
    }
    QVariantList relationChoices;
    for (const auto &candidate : project->tasks)
        if (candidate.id != task.id)
            relationChoices.append(QVariantMap{{"id", candidate.id}, {"label", candidate.id + " · " + candidate.caption}});
    const auto date = QLocale(QLocale::Russian).toString(task.due, "d MMMM yyyy");
    return {{"id", task.id}, {"project", project->name}, {"caption", task.caption},
        {"status", statusLabel(project->visibleStatus(task))}, {"statusId", project->visibleStatus(task)},
        {"savedStatus", task.status}, {"staleReview", staleReview}, {"captionConflict", captionConflict},
        {"due", task.due.toString(Qt::ISODate)},
        {"dateLabel", date}, {"tags", task.tags}, {"level", value(task.data["level"])},
        {"rounds", rounds}, {"attachments", attachments},
        {"comments", comments}, {"history", history}, {"subtasks", getRelations(subtasks)}, {"depends", getRelations(depends)}, {"blocked", getRelations(blocks)},
        {"parents", getRelations(parents)}, {"relationChoices", relationChoices}, {"blockedReason", blockedReason},
        {"blockingReasons", project->blockingReasons(task)}, {"missing", missing},
        {"root", QUrl::fromLocalFile(project->root.absolutePath() + '/')}, {"invalidVersion", invalidVersion}};
}

bool CardController::editRelation(const QString &operation, const QString &other)
{
    return perform([&] {
        project->editRelation(task.id, task.revision, operation, other);
        *project = Project::load(projectPath());
        refresh();
        emit committed();
    }, "Связи сохранены");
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
        require(mime, "Буфер обмена пуст.");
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
        require(!plain.isEmpty(), "В буфере нет текста или изображения.");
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
    require(!image.isNull(), "Не удалось прочитать изображение.");
    const auto relative = attachmentPath("image.png");
    auto &doc = document(editor);
    QSaveFile file(project->root.filePath(relative));
    require(file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit(),
            "Не удалось записать изображение.");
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
    require(project->root.mkpath(directory), "Не удалось создать папку вложений.");
    project->localFile(directory);
    return directory + '/' + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + '-' + QFileInfo(filename).fileName();
}

bool CardController::attachFile(const QUrl &url)
{
    return perform([&] {
        require(url.isLocalFile(), "Выберите локальный файл.");
        const QFileInfo selected(url.toLocalFile());
        require(selected.isFile(), "Выберите файл.");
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
        require(input.open(QIODevice::ReadOnly), "Не удалось открыть вложение.");
        const auto relative = attachmentPath(url.toLocalFile());
        QSaveFile target(project->root.filePath(relative));
        require(target.open(QIODevice::WriteOnly), "Не удалось создать вложение.");
        while (!input.atEnd()) {
            const auto chunk = input.read(65536);
            require(!chunk.isEmpty() && target.write(chunk) == chunk.size(), "Не удалось скопировать вложение.");
        }
        require(target.commit(), "Не удалось записать вложение.");
        try {
            auto data = YAML::Clone(task.data);
            data["attachments"].push_back(relative.toStdString());
            recordEvent(data, "attached", QFileInfo(url.toLocalFile()).fileName());
            commit(data, task);
        } catch (...) {
            QFile::remove(project->root.filePath(relative));
            throw;
        }
    }, "Вложение добавлено");
}

bool CardController::addImage(QQuickTextDocument *editor, int position, const QUrl &url)
{
    return perform([&] {
        require(url.isLocalFile(), "Выберите локальный файл.");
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
        require(cursor.hasSelection(), "Выделите текст для форматирования.");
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
        require(cursor.hasSelection() && format.isImageFormat(), "Установите курсор рядом с изображением.");
        auto image = format.toImageFormat();
        if (direction == 0) {
            require(width >= 24 && width <= 4096, "Ширина изображения должна быть от 24 до 4096 px.");
            image.setWidth(width);
            image.clearProperty(QTextFormat::ImageHeight);
            cursor.setCharFormat(image);
        } else {
            const auto offset = direction < 0 ? cursor.selectionStart() - 1 : cursor.selectionEnd();
            require(offset >= 0 && offset < doc.characterCount() - 1, "Изображение уже у края текста.");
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
        require(!title.isEmpty(), "Введите заголовок задачи.");
        require(due.isEmpty() || QDate::fromString(due, Qt::ISODate).isValid(), "Формат даты — ГГГГ-ММ-ДД.");
        auto &doc = document(editor);
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest && latest->relativePath == task.relativePath, "Задача недоступна по прежнему пути.");
        const bool editedTitle = title != task.caption;
        const auto previousDue = task.due.toString(Qt::ISODate);
        const auto latestDue = latest->due.toString(Qt::ISODate);
        const bool editedDue = due != previousDue;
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
                require(false, "Значение изменилось на диске. Сверьте его с черновиком.");
            }
            return edited && (!conflicting || choice.second != "disk");
        };
        const bool writeTitle = applyField("caption", "Заголовок", task.caption, latest->caption, title, editedTitle);
        const bool writeDue = applyField("due", "Срок", previousDue, latestDue, due, editedDue);
        const bool writeDescription = applyField("description", "Описание", task.description, latest->description, markdown, editedDescription);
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
        commit(data, *latest);
        captionConflict.clear();
        fieldChoices.clear();
        staleReview = false;
        forgetSavedImages();
        verifyVersion();
        emit reloadRequested();
    }, "Карточка сохранена");
}

bool CardController::loadComment(QQuickTextDocument *editor, const QString &reference)
{
    return perform([&] {
        const auto notes = task.data["comments"];
        const auto note = notes[commentIndex(notes, reference)];
        require(value(note["actor"]) == "Владелец", "Можно редактировать свои комментарии.");
        auto &doc = document(editor);
        doc.setBaseUrl(QUrl::fromLocalFile(project->root.absolutePath() + '/'));
        readMarkdown(doc, value(note["body"]));
    });
}

bool CardController::post(QQuickTextDocument *editor, const QString &reference, bool edit)
{
    return perform([&] {
        auto &doc = document(editor);
        const auto markdown = editorMarkdown(doc);
        require(!markdown.trimmed().isEmpty(), "Введите комментарий.");
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest && latest->relativePath == task.relativePath, "Задача недоступна по прежнему пути.");
        auto data = YAML::Clone(latest->data);
        auto notes = data["comments"];
        YAML::Node entry;
        const auto now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
        if (!reference.isEmpty()) {
            auto original = notes[commentIndex(notes, reference)];
            if (edit)
                require(value(original["actor"]) == "Владелец", "Можно редактировать свои комментарии.");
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
        commit(data, *latest);
        forgetSavedImages();
        doc.clear();
        emit reloadRequested();
    }, edit ? "Комментарий сохранён" : "Комментарий добавлен");
}

bool CardController::editMetadata(const QString &tags, const QString &level)
{
    return perform([&] {
        auto data = YAML::Clone(task.data);
        YAML::Node normalized(YAML::NodeType::Sequence);
        QStringList seen;
        for (const auto &entry : tags.split(',')) {
            const auto tag = entry.trimmed();
            if (!tag.isEmpty() && !seen.contains(tag)) {
                normalized.push_back(tag.toStdString());
                seen.append(tag);
            }
        }
        data["tags"] = normalized;
        if (level.trimmed().isEmpty())
            data.remove("level");
        else
            data["level"] = level.trimmed().toStdString();
        recordEvent(data, "updated");
        commit(data, task);
    }, "Теги и приоритет сохранены");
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
        adopt(project->changeStatus(task, target, branch, "Владелец"));
        verifyVersion();
    }, "Статус сохранён");
}

bool CardController::setBlockedReason(const QString &reason)
{
    return perform([&] {
        adopt(project->setBlockedReason(task, reason, "Владелец"));
        verifyVersion();
    }, "Причины блокировки обновлены");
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
    require(candidate.status == "in_review", "Этот раунд уже закрыт.");
    const auto rounds = candidate.data["reviews"];
    require(items(rounds) > 0, "Нет раунда ревью.");
    const auto round = rounds[rounds.size() - 1];
    require(value(round["state"]) == "pending", "Этот раунд уже закрыт.");
    require(!expectedRound.isEmpty() && value(round["round"]) == expectedRound,
            "Раунд изменился. Перечитайте задачу перед решением.");
    return round;
}

void CardController::requireCurrentReview(const Project &fresh)
{
    const auto *latest = fresh.find(task.id);
    require(latest && latest->relativePath == task.relativePath, "Задача недоступна по прежнему пути.");
    if (latest->revision != task.revision) {
        staleReview = true;
        require(false, "Карточка изменилась. Обновите раунд перед решением. Замечание сохранено в поле.");
    }
}

bool CardController::reloadReview()
{
    return perform([&] {
        const auto fresh = Project::load(projectPath());
        const auto *latest = fresh.find(task.id);
        require(latest, "Задача удалена из индекса проекта.");
        task = *latest;
        staleReview = false;
        verifyVersion();
        emit reloadRequested();
    }, "Карточка обновлена. Проверьте актуальный раунд и своё замечание.");
}

bool CardController::decide(const QString &expectedRound, bool accept, const QString &note)
{
    const bool ok = perform([&] {
        require(accept || !note.trimmed().isEmpty(), "Добавьте замечание перед возвратом в работу.");
        const auto fresh = Project::load(projectPath());
        requireCurrentReview(fresh);
        adopt(project->decideReview(task, expectedRound, accept, note));
    }, accept ? "Раунд принят" : "Задача возвращена в работу");
    verifyVersion();
    return ok;
}

void CardController::openReviewFile(const QString &expectedRound, const QString &path)
{
    perform([&] {
        require(!path.isEmpty(), "Укажите файл результата.");
        const auto fresh = Project::load(projectPath());
        requireCurrentReview(fresh);
        const auto verified = fresh.checkReview(pendingReview(task, expectedRound), path);
        require(QDesktopServices::openUrl(QUrl::fromLocalFile(verified)), "Не удалось открыть файл результата.");
    });
}

void CardController::openFile(const QString &path)
{
    perform([&] {
        require(QDesktopServices::openUrl(QUrl::fromLocalFile(project->localFile(path))), "Не удалось открыть файл.");
    });
}
