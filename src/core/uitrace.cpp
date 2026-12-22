#include "uitrace.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QMetaObject>
#include <QMouseEvent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QUrl>

#include <algorithm>

Q_LOGGING_CATEGORY(lcUi, "lattis.ui")

namespace {
QString typeName(const QObject *object)
{
    QString name = QString::fromLatin1(object->metaObject()->className());
    if (const qsizetype at = name.indexOf(QLatin1String("_QMLTYPE")); at > 0)
        name.truncate(at);
    if (const qsizetype at = name.indexOf(QLatin1String("_QML_")); at > 0)
        name.truncate(at);
    return name;
}

bool takesTyping(const QQuickItem *item)
{
    if (!item)
        return false;
    const QString type = typeName(item);
    return type.contains(QLatin1String("TextInput")) || type.contains(QLatin1String("TextEdit"))
        || type.contains(QLatin1String("TextField")) || type.contains(QLatin1String("TextArea"))
        || type.contains(QLatin1String("ComboBox")) || type.contains(QLatin1String("SpinBox"));
}

QString qmlId(QObject *object)
{
    const QQmlContext *context = qmlContext(object);
    return context ? context->nameForObject(object) : QString();
}

// Never the item's text: labels and buttons show friends' names, messages and paths, and logs are
// attached to public issues.
QString describe(QQuickItem *item)
{
    if (!item)
        return QStringLiteral("nothing");
    QString out = typeName(item);
    if (const QString id = qmlId(item); !id.isEmpty())
        out += QLatin1Char('#') + id;
    else if (!item->objectName().isEmpty())
        out += QLatin1Char('#') + item->objectName();
    if (const QQmlContext *context = qmlContext(item); context && !context->baseUrl().isEmpty())
        out += QStringLiteral(" in ") + context->baseUrl().fileName();
    return out;
}

QString describeWithOwner(QQuickItem *item)
{
    QString line = describe(item);
    if (item && qmlId(item).isEmpty()) {
        for (QQuickItem *up = item->parentItem(); up; up = up->parentItem()) {
            if (!qmlId(up).isEmpty()) {
                line += QStringLiteral(", under ") + describe(up);
                break;
            }
        }
    }
    return line;
}

QQuickItem *itemOf(QObject *grabber)
{
    if (auto *item = qobject_cast<QQuickItem *>(grabber))
        return item;
    // A pointer handler: its parent is the item it acts for.
    return grabber ? qobject_cast<QQuickItem *>(grabber->parent()) : nullptr;
}

// Only when nothing grabbed the press: the topmost visible item under it, children in paint order.
QQuickItem *itemAt(QQuickItem *parent, const QPointF &scenePos)
{
    QList<QQuickItem *> children = parent->childItems();
    std::stable_sort(children.begin(), children.end(),
                     [](const QQuickItem *a, const QQuickItem *b) { return a->z() < b->z(); });
    const QPointF local = parent->mapFromScene(scenePos);
    if (parent->clip() && !parent->contains(local))
        return nullptr;
    for (auto it = children.crbegin(); it != children.crend(); ++it) {
        QQuickItem *child = *it;
        if (!child->isVisible() || child->opacity() <= 0)
            continue;
        if (QQuickItem *found = itemAt(child, scenePos))
            return found;
    }
    return parent->contains(local) && parent->width() > 0 && parent->height() > 0 ? parent : nullptr;
}

QQuickItem *clicked(QQuickWindow *window, const QMouseEvent *mouse)
{
    const QEventPoint &point = mouse->points().constFirst();
    if (QQuickItem *item = itemOf(mouse->exclusiveGrabber(point)))
        return item;
    for (const QPointer<QObject> &passive : mouse->passiveGrabbers(point)) {
        if (QQuickItem *item = itemOf(passive.data()))
            return item;
    }
    return itemAt(window->contentItem(), mouse->scenePosition());
}

bool isCommandKey(int key)
{
    return key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Escape || key == Qt::Key_Delete
        || key == Qt::Key_Tab || key == Qt::Key_Backtab || (key >= Qt::Key_F1 && key <= Qt::Key_F12);
}

bool isModifierKey(int key)
{
    return key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Shift || key == Qt::Key_Meta
        || key == Qt::Key_AltGr || key == Qt::Key_Super_L || key == Qt::Key_Super_R;
}

// Typing never reaches the log. Ctrl+Alt is left out everywhere: it is AltGr on many layouts, which
// types characters such as @ into a password box.
bool logsKey(const QKeyEvent *key, const QQuickItem *focus)
{
    if (key->isAutoRepeat() || isModifierKey(key->key()))
        return false;
    if (isCommandKey(key->key()))
        return true;
    if (takesTyping(focus))
        return false;
    const Qt::KeyboardModifiers mods = key->modifiers();
    if ((mods & Qt::ControlModifier) && (mods & Qt::AltModifier))
        return false;
    return mods & (Qt::ControlModifier | Qt::AltModifier);
}

class Tracer : public QObject
{
public:
    using QObject::QObject;

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        auto *window = qobject_cast<QQuickWindow *>(watched);
        if (!window)
            return false;
        if (event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<QKeyEvent *>(event);
            QQuickItem *focus = window->activeFocusItem();
            if (logsKey(key, focus))
                qCInfo(lcUi).noquote() << "key" << QKeySequence(key->keyCombination()).toString() << "in"
                                       << describe(focus);
        } else if (event->type() == QEvent::MouseButtonRelease) {
            // On release the press has been delivered, so the grabber is the control that took it.
            const auto *mouse = static_cast<QMouseEvent *>(event);
            qCInfo(lcUi).noquote() << "click" << describeWithOwner(clicked(window, mouse));
        }
        return false;
    }
};
}

void UiTrace::install(QGuiApplication &app)
{
    auto *tracer = new Tracer(&app);
    app.installEventFilter(tracer);
    QObject::connect(&app, &QGuiApplication::focusObjectChanged, tracer, [](QObject *object) {
        if (auto *item = qobject_cast<QQuickItem *>(object))
            qCInfo(lcUi).noquote() << "focus" << describeWithOwner(item);
    });
}
