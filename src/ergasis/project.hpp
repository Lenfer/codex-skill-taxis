#pragma once

#include <QByteArray>
#include <QDate>
#include <QDir>
#include <QList>
#include <QMap>
#include <QVariant>
#include <QSet>
#include <QStringList>
#include <yaml-cpp/yaml.h>
#include <functional>

QString statusLabel(const QString &status);
QString value(const YAML::Node &node);
QStringList values(const YAML::Node &node);
const QStringList &taskTypes();
QString taskTypeError(const YAML::Node &task);

struct ReviewReport {
    QVariantList blocks;
    QSet<int> embedded;
    QStringList images;
    QString version;
    bool legacy = true;
};
ReviewReport parseReport(const YAML::Node &round);

struct Task {
    QString id;
    QString caption;
    QString description;
    QString status;
    QString relativePath;
    QDate due;
    QStringList tags;
    QByteArray revision;
    YAML::Node data;
    QString source;

    bool blocked() const;
};

struct TaskDeletion {
    QString caption;
    QString commit;
    QStringList files;
    QString token;
    QString blockingTask;
    QString error;
};

struct TaskLinks {
    QStringList parents, children, dependsOn, blocks;
};

struct LinkReceipt {
    QMap<QString, QByteArray> expected;
    QMap<QString, QByteArray> written;
    bool published = false;
};
#ifdef ERGASIS_TEST_FAULTS
extern int failLinkAt;
#endif

struct Project {
    // A controller may observe the exact before/after of its own successful writes.
    using LocalWriteObserver = std::function<void(const Task &, const Task *)>;
    LocalWriteObserver localWriteObserver;
    QDir root;
    QString name;
    QString logo;
    QList<Task> tasks;

    static Project preview(const QString &directory);
    static Project load(const QString &directory);
    const Task *find(const QString &id) const;
    QMap<QString, TaskLinks> linkIndex() const;
    QString visibleStatus(const Task &task) const;
    QStringList blockingReasons(const Task &task) const;
    QString localFile(const QString &relativePath) const;
    Task save(const Task &before, YAML::Node updated) const;
    Task createTask(const QString &caption, const QString &description, const QString &type,
                    const QStringList &tags, const QString &actor) const;
    Task changeStatus(const Task &before, const QString &target, const QString &branch, const QString &actor) const;
    Task planBacklog(const Task &before) const;
    Task setBlockedReason(const Task &before, const QString &reason, const QString &actor) const;
    Task requestReview(const Task &before, const QString &summary, const QStringList &paths, const QString &actor,
                       const QStringList &screenshots = {}, const QStringList &captions = {}) const;
    QByteArray reviewImage(const YAML::Node &review, const QString &path) const;
    Task decideReview(const Task &before, const QString &round, bool accept, const QString &note,
                      const QString &actor = QStringLiteral("Владелец")) const;
    void syncIndex(const QMap<QString, QString> &missing) const;
    void editRelation(const QString &id, const QByteArray &revision, const QString &operation, const QString &other,
                      const QString &actor = QStringLiteral("Владелец"), LinkReceipt *receipt = nullptr) const;
    TaskDeletion planDeletion(const QString &id, const QByteArray &revision) const;
    void deleteTask(const QString &id, const QByteArray &revision, const QString &confirmation) const;
    QString checkReview(const YAML::Node &review, const QString &requestedFile = {}) const;

private:
    static Project loadUnlocked(const QString &directory);
    Task changeStatusChecked(const Task &before, const QString &target, const QString &branch,
                             const QString &actor, bool boardPlanning) const;
    friend class CardController;
    Task replayFields(const Task &before, YAML::Node updated, bool legacyType,
                      const QMap<QString, QByteArray> &images, bool redo) const;
    Task saveUnlocked(const Task &before, YAML::Node updated, bool legacyType = false) const;
};

void recordEvent(YAML::Node &task, const QString &action, const QString &detail = {}, const QString &actor = QStringLiteral("Владелец"));
