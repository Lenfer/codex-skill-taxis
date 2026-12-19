#pragma once

#include "project.hpp"

#include <QObject>
#include <QImage>
#include <QUrl>
#include <functional>
#include <memory>
#include <QVariantMap>

class QQuickTextDocument;
class QImage;

struct EditHistory;
class CardController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap card READ card NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool editing READ isEditing WRITE setEditing)
    Q_PROPERTY(bool displayed READ isVisible WRITE setVisible)

public:
    CardController(std::shared_ptr<Project> project, const Task &task, QObject *parent, std::shared_ptr<EditHistory> history = {});
    static std::shared_ptr<EditHistory> makeHistory();
    Q_INVOKABLE bool replay(bool redo);
    Q_INVOKABLE bool resolveReplay(const QString &choice);
    Q_INVOKABLE void copyDraft(const QString &text);
    Q_INVOKABLE bool discardEdit();
    Q_INVOKABLE QString activeComment() const { return commentRef; }
    QString projectPath() const { return project->root.absolutePath(); }
    QString id() const { return task.id; }
    bool refresh();
    bool isEditing() const { return editing; }
    bool isVisible() const { return displayed; }
    void setEditing(bool value);
    void setVisible(bool value) { displayed = value; }
    ~CardController() override;
    QVariantMap card() const;
    QString message() const { return feedback; }

    Q_INVOKABLE bool load(QQuickTextDocument *editor);
    Q_INVOKABLE bool paste(QQuickTextDocument *editor, int position);
    Q_INVOKABLE bool addImage(QQuickTextDocument *editor, int position, const QUrl &url);
    Q_INVOKABLE bool format(QQuickTextDocument *editor, int start, int end, const QString &style);
    Q_INVOKABLE bool save(QQuickTextDocument *editor, const QString &caption, const QString &due,
                          const QString &resolution = {}, const QString &comparedValue = {}, const QString &field = {});
    Q_INVOKABLE bool post(QQuickTextDocument *editor, const QString &reference = {}, bool edit = false,
                          const QString &choice = {}, const QString &compared = {});
    Q_INVOKABLE bool loadComment(QQuickTextDocument *editor, const QString &reference);
    Q_INVOKABLE bool editMetadata(const QString &type, const QStringList &tags, const QString &level,
                                  const QString &expectedRevision);
    Q_INVOKABLE bool changeStatus(const QString &target);
    Q_INVOKABLE bool setBlockedReason(const QString &reason);
    Q_INVOKABLE bool transformImage(QQuickTextDocument *editor, int position, int width, int direction);
    Q_INVOKABLE bool decide(const QString &expectedRound, bool accept, const QString &note);
    Q_INVOKABLE bool reloadReview();
    Q_INVOKABLE QVariantMap illustration(const QString &round, const QString &path) const;
    Q_INVOKABLE QVariantMap screenshot(const QString &round, int index) const;
    Q_INVOKABLE bool editRelation(const QString &operation, const QString &other);
    Q_INVOKABLE QVariantMap prepareDeletion();
    Q_INVOKABLE bool confirmDeletion(const QString &token);
    Q_INVOKABLE void openReviewFile(const QString &expectedRound, const QString &path);
    Q_INVOKABLE bool attachFile(const QUrl &url);
    Q_INVOKABLE QUrl attachmentUrl(const QString &path) const;
    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE void verifyVersion();

signals:
    void changed();
    void committed();
    void localWrite(const Task &before, const Task *after);
    void reloadRequested();
    void removed();

private:
    std::shared_ptr<Project> project;
    Task task;
    std::shared_ptr<EditHistory> history;
    QString commentRef;
    QString feedback;
    QString invalidVersion;
    QVariantMap captionConflict;
    QMap<QString, QPair<QString, QString>> fieldChoices;
    QStringList staged;
    bool acceptingReplay = false;
    bool editing = false;
    bool displayed = false;
    bool missing = false;
    bool staleReview = false;

    bool perform(const std::function<void()> &action, const QString &success = {});
    void insertImage(QQuickTextDocument *editor, int position, const QImage &image);
    void includeImages(YAML::Node &data, const QString &markdown) const;
    void forgetSavedImages();
    void commit(YAML::Node data, const Task &before, const QStringList &keys = {},
                const QString &commentId = {}, const QString &previousBody = {});
    void syncHistory(const Task &current);
    void adopt(Task updated);
    YAML::Node pendingReview(const Task &candidate, const QString &expectedRound) const;
    void requireCurrentReview(const Project &fresh);
    QString attachmentPath(const QString &filename) const;
};
