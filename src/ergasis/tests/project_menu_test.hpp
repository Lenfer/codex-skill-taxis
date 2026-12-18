#pragma once

#include <QDir>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <stdexcept>

namespace ProjectMenuTest {
inline void require(bool condition, const char *reason)
{
    if (!condition) throw std::runtime_error(reason);
}
inline QQuickItem *item(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name) return root;
    for (auto *child : root->childItems())
        if (auto *found = item(child, name)) return found;
    return nullptr;
}
inline QQuickItem *need(QQuickItem *root, const QString &name)
{
    auto *found = item(root, name);
    require(found, qPrintable("missing item " + name));
    return found;
}
inline void click(QQuickWindow *window, QQuickItem *target, Qt::MouseButton button = Qt::LeftButton)
{
    QTest::mouseClick(window, button, Qt::NoModifier, target->mapToScene(target->boundingRect().center()).toPoint());
    QTest::qWait(150);
}
inline QQuickItem *openMenu(QQuickWindow *window, const QString &project, bool keyboard = false, Qt::Key key = Qt::Key_F10)
{
    auto *scene = window->contentItem();
    auto *row = need(scene, "project-" + project);
    if (keyboard) {
        row->forceActiveFocus();
        QTest::keyClick(window, key, key == Qt::Key_F10 ? Qt::ShiftModifier : Qt::NoModifier);
        QTest::qWait(150);
    } else {
        click(window, row, Qt::RightButton);
    }
    auto *mark = need(scene, "markProjectRead-" + project);
    auto *remove = need(scene, "deleteProject-" + project);
    require(mark->isVisible() && remove->isVisible() && mark->height() == 30 && remove->height() == 30
          && mark->mapToScene(QPointF()).y() + 30 <= remove->mapToScene(QPointF()).y(), "menu order/geometry");
    require(mark->mapToScene(QPointF()).x() >= 0 && remove->mapToScene(remove->boundingRect().bottomRight()).x() <= window->width()
          && remove->mapToScene(remove->boundingRect().bottomRight()).y() <= window->height(), "menu clipped");
    return mark;
}
inline void shot(QQuickWindow *window, const QString &name)
{
    const auto dir = qEnvironmentVariable("ERGASIS_PROJECT_READ_SHOTS");
    if (!dir.isEmpty()) require(window->grabWindow().save(QDir(dir).filePath(name + ".png")), "save screenshot");
}
}
