#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QEvent>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QStringList>
#include <QTimer>

class QQuickItem;
class QQuickWindow;

// See docs/code/core.md.
class UiDriver : public QObject
{
    Q_OBJECT

public:
    UiDriver(QQuickWindow *window, const QString &scriptPath, QObject *parent = nullptr);

    void start();

private:
    struct Command
    {
        int line = 0;
        QString name;
        QString argument;
    };

    void step();
    bool tryCommand(const Command &command);
    void fail(const QString &reason);
    void finish(int code);
    QList<QQuickWindow *> windows() const;
    QQuickWindow *keyTarget() const;
    QQuickItem *checkableBeside(const QString &text) const;
    QQuickItem *find(const QString &text, bool contains = false, bool first = false) const;
    // How many visible items have exactly this text.
    qsizetype count(const QString &text) const;
    QStringList visibleTexts() const;
    void click(QQuickItem *item, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void drag(QQuickItem *item, const QPointF &offset);
    static void mouse(QQuickWindow *window, QEvent::Type type, const QPointF &scene, Qt::MouseButton button,
                      Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    bool key(const QString &name);
    void type(const QString &text);

    QQuickWindow *m_window;
    QList<Command> m_commands;
    qsizetype m_index = 0;
    QElapsedTimer m_waiting;
    // Where the left button is held down by `press`; null when it isn't.
    QPointer<QQuickWindow> m_held;
    QPointF m_pointer;
    QTimer m_poll;
    bool m_started = false;
};
