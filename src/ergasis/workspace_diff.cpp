#include "workspace.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QSet>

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

}

QVariantMap Workspace::baseline(const Task &task)
{
    const auto rounds = task.data["reviews"];
    return {{"revision", QString::fromLatin1(task.revision)}, {"caption", task.caption},
        {"description", task.description}, {"status", task.status}, {"due", task.due.toString(Qt::ISODate)},
        {"tags", task.tags}, {"comments", fingerprints(task.data["comments"])},
        {"attachments", fingerprints(task.data["attachments"])},
        {"review", entryCount(rounds) ? fingerprint(rounds[rounds.size() - 1]) : QString()},
        {"source", task.source}};
}

QVariantList Workspace::yamlDiff(const QString &before, const QString &after, const QString &path)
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
