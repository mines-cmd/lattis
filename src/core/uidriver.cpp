#include "uidriver.h"

#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QMetaEnum>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTextDocumentFragment>
#include <QTextStream>

#include <algorithm>

Q_LOGGING_CATEGORY(lcUiTest, "lattis.uitest")

namespace {
constexpr int ItemTimeoutMs = 2000;
constexpr int ScriptTimeoutMs = 60000;
constexpr int PollMs = 50;
// Pages slide and fade; a click right after the last one would land on the page that is leaving.
constexpr int SettleMs = 250;

bool shownOnScreen(const QQuickItem *item)
{
    if (!item->isVisible() || item->width() <= 0 || item->height() <= 0)
        return false;
    for (const QQuickItem *at = item; at; at = at->parentItem()) {
        if (at->opacity() <= 0.05)
            return false;
    }
    return true;
}

// A script names a text by what it shows: a styled one (a bold name in a row's title) also matches without its tags.
QString shownText(const QQuickItem *item, const char *name)
{
    const QVariant value = item->property(name);
    if (value.typeId() != QMetaType::QString)
        return {};
    const QString text = value.toString();
    const QVariant format = item->property("textFormat");
    constexpr int RichText = 1, AutoText = 2, StyledText = 4;
    const int f = format.isValid() ? format.toInt() : -1;
    if (f == RichText || f == StyledText || (f == AutoText && Qt::mightBeRichText(text)))
        return QTextDocumentFragment::fromHtml(text).toPlainText();
    return text;
}

QPointF center(const QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
}

void collect(QQuickItem *item, const std::function<void(QQuickItem *)> &visit)
{
    visit(item);
    for (QQuickItem *child : item->childItems())
        collect(child, visit);
}
}

UiDriver::UiDriver(QQuickWindow *window, const QString &scriptPath, QObject *parent)
    : QObject(parent), m_window(window)
{
    QFile file(scriptPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCInfo(lcUiTest).noquote() << "FAIL can't read" << scriptPath;
        QTimer::singleShot(0, this, [this] { finish(1); });
        return;
    }
    QTextStream in(&file);
    for (int number = 1; !in.atEnd(); ++number) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        const qsizetype space = line.indexOf(u' ');
        m_commands.append({number, space < 0 ? line : line.first(space),
                           space < 0 ? QString() : line.sliced(space + 1).trimmed()});
    }
    m_poll.setInterval(PollMs);
    connect(&m_poll, &QTimer::timeout, this, &UiDriver::step);
}

void UiDriver::start()
{
    if (m_started)
        return;
    m_started = true;
    QTimer::singleShot(ScriptTimeoutMs, this, [this] { fail(QStringLiteral("the script ran past 60 s")); });
    m_waiting.start();
    m_poll.start();
}

void UiDriver::step()
{
    if (m_index >= m_commands.size()) {
        qCInfo(lcUiTest).noquote() << "done";
        finish(0);
        return;
    }
    const Command &command = m_commands.at(m_index);
    if (tryCommand(command)) {
        ++m_index;
        m_waiting.restart();
        return;
    }
    if (m_waiting.elapsed() > ItemTimeoutMs) {
        fail(QStringLiteral("line %1: %2 %3 didn't happen. On screen: %4")
                 .arg(command.line)
                 .arg(command.name, command.argument, visibleTexts().join(QStringLiteral(" | "))));
    }
}

bool UiDriver::tryCommand(const Command &command)
{
    // A command that waits for a state leaves the poll running; one that acts once pauses it so the page can settle.
    const auto settle = [this] {
        m_poll.stop();
        QTimer::singleShot(SettleMs, this, [this] { m_poll.start(); });
    };

    if (command.name == u"wait") {
        m_poll.stop();
        QTimer::singleShot(command.argument.toInt(), this, [this] { m_poll.start(); });
        return true;
    }
    if (command.name == u"click") {
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        click(item);
        qCInfo(lcUiTest).noquote() << "click" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"click-first") {
        QQuickItem *item = find(command.argument, false, true);
        if (!item)
            return false;
        click(item);
        qCInfo(lcUiTest).noquote() << "click-first" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"shift-click" || command.name == u"ctrl-click") {
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        click(item, Qt::LeftButton, command.name == u"ctrl-click" ? Qt::ControlModifier : Qt::ShiftModifier);
        qCInfo(lcUiTest).noquote() << command.name << command.argument;
        settle();
        return true;
    }
    if (command.name == u"rightclick") {
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        click(item, Qt::RightButton);
        qCInfo(lcUiTest).noquote() << "rightclick" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"hover") {
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        m_pointer = center(item);
        mouse(m_held ? m_held.data() : item->window(), QEvent::MouseMove, m_pointer, Qt::NoButton,
              m_held ? Qt::LeftButton : Qt::NoButton);
        qCInfo(lcUiTest).noquote() << "hover" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"press") {
        if (m_held) {
            fail(QStringLiteral("line %1: press while the button is held").arg(command.line));
            return false;
        }
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        m_held = item->window();
        m_pointer = center(item);
        mouse(m_held, QEvent::MouseMove, m_pointer, Qt::NoButton, Qt::NoButton);
        mouse(m_held, QEvent::MouseButtonPress, m_pointer, Qt::LeftButton, Qt::LeftButton);
        qCInfo(lcUiTest).noquote() << "press" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"release") {
        if (!m_held) {
            fail(QStringLiteral("line %1: release without a press").arg(command.line));
            return false;
        }
        mouse(m_held, QEvent::MouseButtonRelease, m_pointer, Qt::LeftButton, Qt::NoButton);
        m_held = nullptr;
        qCInfo(lcUiTest).noquote() << "release";
        settle();
        return true;
    }
    if (command.name == u"drag") {
        const qsizetype by = command.argument.lastIndexOf(u" by ");
        const QStringList offset = by < 0 ? QStringList() : command.argument.sliced(by + 4).split(u' ');
        if (offset.size() != 2) {
            fail(QStringLiteral("line %1: drag wants '<text> by <dx> <dy>'").arg(command.line));
            return false;
        }
        QQuickItem *item = find(command.argument.first(by));
        if (!item)
            return false;
        drag(item, QPointF(offset[0].toDouble(), offset[1].toDouble()));
        qCInfo(lcUiTest).noquote() << "drag" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"scroll-to") {
        // The item's page is a Flickable: bring the item to its middle, as a wheel would, so a click can reach it.
        QQuickItem *item = find(command.argument);
        if (!item)
            return false;
        for (QQuickItem *at = item->parentItem(); at; at = at->parentItem()) {
            if (!at->property("contentY").isValid() || !at->property("contentHeight").isValid())
                continue;
            const double inside = at->mapFromItem(item, QPointF(0, item->height() / 2)).y() + at->property("contentY").toDouble();
            const double most = std::max(0.0, at->property("contentHeight").toDouble() - at->height());
            at->setProperty("contentY", std::clamp(inside - at->height() / 2, 0.0, most));
            break;
        }
        qCInfo(lcUiTest).noquote() << "scroll-to" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"key") {
        if (!key(command.argument)) {
            fail(QStringLiteral("line %1: unknown key %2").arg(command.line).arg(command.argument));
            return false;
        }
        qCInfo(lcUiTest).noquote() << "key" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"type") {
        type(command.argument);
        qCInfo(lcUiTest).noquote() << "type" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"toggle") {
        QQuickItem *control = checkableBeside(command.argument);
        if (!control)
            return false;
        click(control);
        qCInfo(lcUiTest).noquote() << "toggle" << command.argument;
        settle();
        return true;
    }
    if (command.name == u"expect-on" || command.name == u"expect-off") {
        const QQuickItem *control = checkableBeside(command.argument);
        return control && control->property("checked").toBool() == (command.name == u"expect-on");
    }
    if (command.name == u"expect")
        return find(command.argument) != nullptr;
    if (command.name == u"expect-not")
        return find(command.argument) == nullptr;
    if (command.name == u"expect-has")
        return find(command.argument, true) != nullptr;
    if (command.name == u"expect-not-has")
        return find(command.argument, true) == nullptr;
    if (command.name == u"expect-count") {
        const qsizetype space = command.argument.indexOf(u' ');
        bool ok = false;
        const qsizetype wanted = space < 0 ? -1 : command.argument.first(space).toInt(&ok);
        if (!ok) {
            fail(QStringLiteral("line %1: expect-count wants '<n> <text>'").arg(command.line));
            return false;
        }
        return count(command.argument.sliced(space + 1)) == wanted;
    }
    if (command.name == u"expect-above") {
        const QStringList parts = command.argument.split(QStringLiteral(" | "));
        if (parts.size() != 2) {
            fail(QStringLiteral("line %1: expect-above wants '<text> | <text>'").arg(command.line));
            return false;
        }
        const QQuickItem *upper = find(parts[0]);
        const QQuickItem *lower = find(parts[1]);
        return upper && lower && center(upper).y() < center(lower).y();
    }
    if (command.name == u"expect-fits") {
        const QQuickItem *item = find(command.argument);
        if (!item || !item->property("contentWidth").isValid())
            return false;
        const double drawn = item->property("contentWidth").toDouble();
        const double room = item->width() - item->property("leftPadding").toDouble()
            - item->property("rightPadding").toDouble();
        return drawn <= room + 0.5 && drawn <= item->parentItem()->width() + 0.5;
    }
    if (command.name == u"shot") {
        keyTarget()->grabWindow().save(command.argument);
        return true;
    }
    if (command.name == u"quit") {
        qCInfo(lcUiTest).noquote() << "done";
        finish(0);
        return true;
    }
    fail(QStringLiteral("line %1: unknown command %2").arg(command.line).arg(command.name));
    return false;
}

QList<QQuickWindow *> UiDriver::windows() const
{
    QList<QQuickWindow *> result{m_window};
    for (QWindow *window : QGuiApplication::topLevelWindows()) {
        auto *quick = qobject_cast<QQuickWindow *>(window);
        if (quick && quick != m_window && quick->isVisible())
            result.append(quick);
    }
    return result;
}

QQuickWindow *UiDriver::keyTarget() const
{
    // A window opened from the main one (Settings) is the one the user is working in.
    return windows().last();
}

QQuickItem *UiDriver::find(const QString &text, bool contains, bool first) const
{
    QQuickItem *found = nullptr;
    // The last match is the one drawn on top; a window opened later is above the main one.
    for (QQuickWindow *window : windows()) {
        collect(window->contentItem(), [&](QQuickItem *item) {
            // An icon button has no text; its tip names it, and a disabled one can't be clicked.
            const auto matches = [&](const char *name) {
                if (item->property(name).typeId() != QMetaType::QString)
                    return false;
                const auto hit = [&](const QString &value) { return contains ? value.contains(text) : value == text; };
                return (hit(shownText(item, name)) || hit(item->property(name).toString())) && shownOnScreen(item);
            };
            if (!(first && found) && (matches("text") || (matches("tip") && item->isEnabled())))
                found = item;
        });
    }
    return found;
}

qsizetype UiDriver::count(const QString &text) const
{
    qsizetype found = 0;
    for (QQuickWindow *window : windows()) {
        collect(window->contentItem(), [&](QQuickItem *item) {
            if (item->property("text").typeId() == QMetaType::QString
                && (shownText(item, "text") == text || item->property("text").toString() == text) && shownOnScreen(item))
                ++found;
        });
    }
    return found;
}

QQuickItem *UiDriver::checkableBeside(const QString &text) const
{
    QQuickItem *label = find(text);
    // A switch or check box has no text of its own: it sits in the same row as its label.
    QQuickItem *row = label ? label->parentItem() : nullptr;
    for (int levels = 0; row && levels < 3; ++levels, row = row->parentItem()) {
        QQuickItem *found = nullptr;
        collect(row, [&](QQuickItem *item) {
            if (!found && item->property("checkable").toBool() && shownOnScreen(item))
                found = item;
        });
        if (found)
            return found;
    }
    return nullptr;
}

QStringList UiDriver::visibleTexts() const
{
    QStringList texts;
    collect(keyTarget()->contentItem(), [&](QQuickItem *item) {
        const QString value = shownText(item, "text");
        if (!value.isEmpty() && shownOnScreen(item) && texts.size() < 120)
            texts.append(value.left(30));
    });
    return texts;
}

void UiDriver::mouse(QQuickWindow *window, QEvent::Type type, const QPointF &scene, Qt::MouseButton button,
                     Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
{
    QMouseEvent event(type, scene, scene, window->mapToGlobal(scene.toPoint()), button, buttons, modifiers);
    QCoreApplication::sendEvent(window, &event);
}

void UiDriver::click(QQuickItem *item, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    QQuickWindow *window = item->window();
    const QPointF scene = center(item);
    mouse(window, QEvent::MouseMove, scene, Qt::NoButton, Qt::NoButton, modifiers);
    mouse(window, QEvent::MouseButtonPress, scene, button, button, modifiers);
    mouse(window, QEvent::MouseButtonRelease, scene, button, Qt::NoButton, modifiers);
}

void UiDriver::drag(QQuickItem *item, const QPointF &offset)
{
    QQuickWindow *window = item->window();
    const QPointF start = center(item);
    mouse(window, QEvent::MouseMove, start, Qt::NoButton, Qt::NoButton);
    mouse(window, QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    // A first short move gets past the drag distance, as a hand's would, then the rest in one.
    mouse(window, QEvent::MouseMove, start + QPointF(2 * QGuiApplication::styleHints()->startDragDistance(), 0),
          Qt::NoButton, Qt::LeftButton);
    mouse(window, QEvent::MouseMove, start + offset, Qt::NoButton, Qt::LeftButton);
    mouse(window, QEvent::MouseButtonRelease, start + offset, Qt::LeftButton, Qt::NoButton);
}

bool UiDriver::key(const QString &name)
{
    QStringList parts = name.split(u'+');
    const QString keyName = parts.takeLast();
    Qt::KeyboardModifiers modifiers;
    for (const QString &part : parts) {
        if (part == u"Ctrl")
            modifiers |= Qt::ControlModifier;
        else if (part == u"Shift")
            modifiers |= Qt::ShiftModifier;
        else if (part == u"Alt")
            modifiers |= Qt::AltModifier;
        else
            return false;
    }
    bool ok = false;
    const int value = QMetaEnum::fromType<Qt::Key>().keyToValue(("Key_" + keyName.toLatin1()).constData(), &ok);
    if (!ok)
        return false;
    QQuickWindow *window = keyTarget();
    QKeyEvent press(QEvent::KeyPress, value, modifiers);
    QCoreApplication::sendEvent(window, &press);
    QKeyEvent release(QEvent::KeyRelease, value, modifiers);
    QCoreApplication::sendEvent(window, &release);
    return true;
}

void UiDriver::type(const QString &text)
{
    QQuickWindow *window = keyTarget();
    for (const QChar ch : text) {
        const int value = ch.isLetter() && ch.unicode() < 128 ? ch.toUpper().unicode() : ch.unicode();
        const Qt::KeyboardModifiers modifiers = ch.isUpper() ? Qt::ShiftModifier : Qt::NoModifier;
        QKeyEvent press(QEvent::KeyPress, value, modifiers, QString(ch));
        QCoreApplication::sendEvent(window, &press);
        QKeyEvent release(QEvent::KeyRelease, value, modifiers, QString(ch));
        QCoreApplication::sendEvent(window, &release);
    }
}

void UiDriver::fail(const QString &reason)
{
    qCInfo(lcUiTest).noquote() << "FAIL" << reason;
    finish(1);
}

void UiDriver::finish(int code)
{
    m_poll.stop();
    QCoreApplication::exit(code);
}
