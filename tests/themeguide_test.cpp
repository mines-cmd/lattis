#include "themeschema.h"

#include <algorithm>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

namespace {
struct Names
{
    QSet<QString> keys;
    QSet<QString> choices;
};

struct Line
{
    QString where;
    QString text;
};

QString toString(std::string_view s)
{
    return QString::fromUtf8(s.data(), qsizetype(s.size()));
}

QList<Line> readPage(const QString &name)
{
    QFile file(QStringLiteral(DOCS_DIR "/guide/") + name);
    if (!file.open(QIODevice::ReadOnly))
        qFatal("cannot read %s", qPrintable(file.fileName()));
    QList<Line> lines;
    const QStringList texts = QString::fromUtf8(file.readAll()).split(u'\n');
    for (qsizetype i = 0; i < texts.size(); ++i)
        lines.append({name + u':' + QString::number(i + 1), texts[i]});
    return lines;
}

QStringList pages(const QString &pattern)
{
    return QDir(QStringLiteral(DOCS_DIR "/guide")).entryList({pattern}, QDir::Files, QDir::Name);
}

QStringList codeSpans(const QString &text)
{
    static const QRegularExpression span(QStringLiteral("`([^`]+)`"));
    QStringList result;
    for (auto it = span.globalMatch(text); it.hasNext();)
        result.append(it.next().captured(1));
    return result;
}

// A heading's anchor as the site that shows the guide makes it.
QString anchor(const QString &heading)
{
    QString result;
    for (const QChar c : heading.toLower()) {
        if (c.isLetterOrNumber() || c == u'_' || c == u'-')
            result += c;
        else if (c == u' ')
            result += u'-';
    }
    return result;
}
}

// The guide names theme settings by hand, so nothing but this keeps a removed or renamed one out of it.
class ThemeGuideTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        for (const auto &setting : ThemeSchema::settings()) {
            Names &names = m_sections[toString(setting.section)];
            names.keys.insert(toString(setting.key));
            const QStringList choices = toString(setting.choices).split(u' ', Qt::SkipEmptyParts);
            names.choices.unite(QSet<QString>(choices.begin(), choices.end()));
        }
        QVERIFY(!pages(QStringLiteral("customize-*.md")).isEmpty());
    }

    // The Customize reference: a section per part, each bullet starting with the settings it explains.
    void referencePagesListEverySetting()
    {
        static const QRegularExpression title(QStringLiteral("\\(`\\[([a-z_]+)\\]`\\)$"));
        static const QRegularExpression entry(
            QStringLiteral("^- (`[^`]+`(?:(?:, and |, | and |; )`[^`]+`)*):"));
        QStringList problems;
        QSet<QString> listed;
        for (const QString &page : pages(QStringLiteral("customize-*.md"))) {
            QString section;
            for (const Line &line : readPage(page)) {
                if (line.text.startsWith(u"## ")) {
                    section = title.match(line.text).captured(1);
                    if (!m_sections.contains(section))
                        problems << line.where + QStringLiteral(": no theme section in the heading \"%1\"").arg(line.text);
                    continue;
                }
                if (section.isEmpty())
                    continue;
                if (line.text.startsWith(u"- ")) {
                    const auto match = entry.match(line.text);
                    if (!match.hasMatch())
                        problems << line.where + QStringLiteral(": the bullet doesn't start with setting names and a colon");
                    for (const QString &key : codeSpans(match.captured(1))) {
                        if (m_sections.value(section).keys.contains(key))
                            listed.insert(section + u'.' + key);
                        else
                            problems << line.where + QStringLiteral(": [%1] has no setting %2").arg(section, key);
                    }
                }
                checkSpans(line, section, problems);
            }
        }
        for (const auto &setting : ThemeSchema::settings()) {
            const QString name = toString(setting.section) + u'.' + toString(setting.key);
            if (!listed.contains(name))
                problems << QStringLiteral("no customize-*.md page lists ") + name;
        }
        QVERIFY2(problems.isEmpty(), qPrintable(u'\n' + problems.join(u'\n')));
    }

    void commonWishesNameSettings()
    {
        QHash<QString, QString> sectionAt;
        static const QRegularExpression heading(QStringLiteral("^##+ (.*)$"));
        static const QRegularExpression title(QStringLiteral("\\(`\\[([a-z_]+)\\]`\\)$"));
        for (const QString &page : pages(QStringLiteral("customize-*.md"))) {
            QString section;
            QHash<QString, int> seen;
            for (const Line &line : readPage(page)) {
                const auto match = heading.match(line.text);
                if (!match.hasMatch())
                    continue;
                if (line.text.startsWith(u"## "))
                    section = title.match(line.text).captured(1);
                QString name = anchor(match.captured(1));
                if (const int before = seen[name]++)
                    name += u'-' + QString::number(before);
                sectionAt.insert(page + u'#' + name, section);
            }
        }

        static const QRegularExpression row(
            QStringLiteral("^\\| [^|]+ \\| (.+) in \\[[^\\]]+\\]\\(([^)]+)\\) \\|$"));
        QStringList problems;
        int rows = 0;
        for (const Line &line : readPage(QStringLiteral("customize.md"))) {
            const auto match = row.match(line.text);
            if (!match.hasMatch())
                continue;
            ++rows;
            const QString target = match.captured(2);
            if (!sectionAt.contains(target)) {
                problems << line.where + QStringLiteral(": no heading at ") + target;
                continue;
            }
            const QString section = sectionAt.value(target);
            for (const QString &key : codeSpans(match.captured(1))) {
                if (!m_sections.value(section).keys.contains(key))
                    problems << line.where + QStringLiteral(": [%1] has no setting %2").arg(section, key);
            }
        }
        QVERIFY(rows > 0);
        QVERIFY2(problems.isEmpty(), qPrintable(u'\n' + problems.join(u'\n')));
    }

    void themesPageSectionsNameSettings()
    {
        static const QRegularExpression bullet(QStringLiteral("^- \\*\\*`\\[([a-z_]+)\\]`\\*\\*"));
        QStringList problems;
        int bullets = 0;
        for (const Line &line : readPage(QStringLiteral("themes.md"))) {
            const auto match = bullet.match(line.text);
            if (!match.hasMatch())
                continue;
            ++bullets;
            checkSpans(line, match.captured(1), problems);
        }
        QVERIFY(bullets > 0);
        QVERIFY2(problems.isEmpty(), qPrintable(u'\n' + problems.join(u'\n')));
    }

    void themesPageExamplesUseSettings()
    {
        static const QRegularExpression table(QStringLiteral("^\\[([a-z_]+)\\]$"));
        static const QRegularExpression value(QStringLiteral("^([a-z0-9_]+) *="));
        QStringList problems;
        bool toml = false;
        QString section;
        int values = 0;
        for (const Line &line : readPage(QStringLiteral("themes.md"))) {
            if (line.text.startsWith(u"```")) {
                toml = line.text == u"```toml";
                section.clear();
                continue;
            }
            if (!toml)
                continue;
            if (const auto match = table.match(line.text); match.hasMatch()) {
                section = match.captured(1);
                if (!m_sections.contains(section))
                    problems << line.where + QStringLiteral(": no theme section ") + section;
            } else if (const auto assigned = value.match(line.text); assigned.hasMatch() && !section.isEmpty()) {
                ++values;
                if (!m_sections.value(section).keys.contains(assigned.captured(1)))
                    problems << line.where + QStringLiteral(": [%1] has no setting %2").arg(section, assigned.captured(1));
            }
        }
        QVERIFY(values > 0);
        QVERIFY2(problems.isEmpty(), qPrintable(u'\n' + problems.join(u'\n')));
    }

    // Any page: `section.key`, `[section] key`, and "`key` in `[section]`" or "`key` settings of `[section]`".
    // A section that isn't the theme's is settings.toml's and is left alone.
    void namesWithASectionExist()
    {
        static const QRegularExpression dotted(QStringLiteral("^\"?@?([a-z_]+)\\.([a-z0-9_]+)\"?$"));
        static const QRegularExpression prefixed(QStringLiteral("^\\[([a-z_]+)\\] ([a-z0-9_]+)$"));
        static const QRegularExpression after(QStringLiteral(
            "(`[a-z0-9_]+\\*?`(?:(?:, and |, | and )`[a-z0-9_]+\\*?`)*) (?:in|settings of) `\\[([a-z_]+)\\]`"));
        static const QSet<QString> extensions{QStringLiteral("toml"), QStringLiteral("json"), QStringLiteral("md")};
        QStringList problems;
        int checked = 0;
        const auto check = [&](const Line &line, const QString &section, const QString &key) {
            if (!m_sections.contains(section) || extensions.contains(key))
                return;
            ++checked;
            if (!has(m_sections.value(section).keys, key))
                problems << line.where + QStringLiteral(": [%1] has no setting %2").arg(section, key);
        };
        for (const QString &page : pages(QStringLiteral("*.md"))) {
            for (const Line &line : readPage(page)) {
                for (const QString &span : codeSpans(line.text)) {
                    if (const auto match = dotted.match(span); match.hasMatch())
                        check(line, match.captured(1), match.captured(2));
                    if (const auto match = prefixed.match(span); match.hasMatch())
                        check(line, match.captured(1), match.captured(2));
                }
                for (auto it = after.globalMatch(line.text); it.hasNext();) {
                    const auto match = it.next();
                    for (const QString &key : codeSpans(match.captured(1)))
                        check(line, match.captured(2), key);
                }
            }
        }
        QVERIFY(checked > 0);
        QVERIFY2(problems.isEmpty(), qPrintable(u'\n' + problems.join(u'\n')));
    }

private:
    // `name_*` stands for every setting that starts with `name_`.
    static bool has(const QSet<QString> &keys, const QString &name)
    {
        if (!name.endsWith(u'*'))
            return keys.contains(name);
        const QString start = name.chopped(1);
        return std::any_of(keys.begin(), keys.end(), [&](const QString &key) { return key.startsWith(start); });
    }

    // Every code span of a line about `section`: a setting or a value of one, there or in a section the line names.
    void checkSpans(const Line &line, const QString &section, QStringList &problems) const
    {
        static const QSet<QString> notNames{
            QStringLiteral("_end"), QStringLiteral("X"), QStringLiteral("X_end"), QStringLiteral("@name"),
            QStringLiteral("\"@my_color\""), QStringLiteral("color = \"#rrggbb\""),
            QStringLiteral("library/platforms.toml")};
        static const QRegularExpression mention(QStringLiteral("\\[([a-z_]+)\\]"));
        static const QRegularExpression table(QStringLiteral("^\\[([a-z_]+)\\](?: ([a-z0-9_]+))?$"));
        static const QRegularExpression dotted(QStringLiteral("^\"?@?([a-z_]+)\\.([a-z0-9_]+)\"?$"));
        static const QRegularExpression assigned(QStringLiteral("^([a-z0-9_]+) = "));

        QSet<QString> keys = m_sections.value(section).keys;
        QSet<QString> choices = m_sections.value(section).choices;
        for (auto it = mention.globalMatch(line.text); it.hasNext();) {
            const Names other = m_sections.value(it.next().captured(1));
            keys.unite(other.keys);
            choices.unite(other.choices);
        }

        for (const QString &span : codeSpans(line.text)) {
            if (notNames.contains(span))
                continue;
            bool known = false;
            if (const auto match = table.match(span); match.hasMatch()) {
                known = m_sections.contains(match.captured(1))
                    && (match.captured(2).isEmpty()
                        || m_sections.value(match.captured(1)).keys.contains(match.captured(2)));
            } else if (const auto path = dotted.match(span); path.hasMatch()) {
                known = m_sections.value(path.captured(1)).keys.contains(path.captured(2));
            } else if (const auto set = assigned.match(span); set.hasMatch()) {
                known = keys.contains(set.captured(1));
            } else {
                known = has(keys, span) || choices.contains(span);
            }
            if (!known)
                problems << line.where + QStringLiteral(": `%1` is no setting or value of [%2]").arg(span, section);
        }
    }

    QHash<QString, Names> m_sections;
};

QTEST_APPLESS_MAIN(ThemeGuideTest)
#include "themeguide_test.moc"
