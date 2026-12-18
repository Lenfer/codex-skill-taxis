#pragma once

#include "project.hpp"

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <memory>

struct EditHistory;
class Workspace final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList projects READ projects NOTIFY changed)
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString planningMessage READ planningMessage NOTIFY planningMessageChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion CONSTANT)

public:
    explicit Workspace(bool rememberProjects = true);
    QVariantList projects() const { return directories; }
    QVariantList tasks() const;
    QString current() const;
    QString message() const { return feedback; }
    QString planningMessage() const { return planningFeedback; }
    bool reducedMotion() const { return qEnvironmentVariableIsSet("ERGASIS_REDUCED_MOTION"); }

    Q_INVOKABLE QVariantList tasksForProject(const QString &path) const
    {
        return path == current() ? tasks() : QVariantList{};
    }
    Q_INVOKABLE bool openProject(const QUrl &folder);
    Q_INVOKABLE void disconnectProject(const QUrl &folder);
    Q_INVOKABLE bool taskAvailable(const QString &id) const;
    Q_INVOKABLE bool planBacklog(const QString &path, const QString &id, const QString &revision);
    Q_INVOKABLE void clearPlanningMessage();
    Q_INVOKABLE QObject *openCard(const QString &id);
    Q_INVOKABLE void closeCard(QObject *card);
    Q_INVOKABLE QVariantList taskChanges(const QString &id) const;
    Q_INVOKABLE void markChangesRead(const QString &id, const QStringList &eventIds);
    Q_INVOKABLE void markBoardChangesRead();
    Q_INVOKABLE void refresh();

signals:
    void changed();
    void planningMessageChanged();

private:
    std::shared_ptr<Project> project;
    QHash<QString, QHash<QString, std::shared_ptr<EditHistory>>> histories;
    QVariantList directories;
    QString feedback;
    QString planningFeedback;
    QHash<QString, QHash<QString, QVariantList>> changes;
    QHash<QString, QVariantMap> baselines;
    QFileSystemWatcher watcher;
    QTimer refreshTimer;
    bool remember;

    void watch();
    void storeProjects();
    void captureChanges(const Project &fresh);
    bool storeChanges(const QString &path, bool sync = false) const;
    QVariantMap projectItem(const QString &path, const QString &name, const QString &logo = {}) const;
};
