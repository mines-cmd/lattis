#include "gridlines.h"
#include "librarytestbase.h"

#include <QAbstractListModel>
#include <QPersistentModelIndex>

namespace {

struct Entry
{
    bool header = false;
    QString id; // a header's is its group
    QString group;
    int count = 0;
    bool collapsed = false;
    bool favorite = false;
};

// Rows shaped like Library's: headers with a group, count and collapsed state, games under them.
class FakeRows : public QAbstractListModel
{
public:
    QList<Entry> rows;

    enum Role { IsHeader = Qt::UserRole + 1, GameId, Title, Group, Count, Collapsed, Favorite };

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(rows.size()); }
    QVariant data(const QModelIndex &index, int role) const override
    {
        const Entry &e = rows.at(index.row());
        switch (role) {
        case IsHeader:
            return e.header;
        case GameId:
            return e.header ? QString() : e.id;
        case Title:
            return e.header ? e.group.toUpper() : e.id;
        case Group:
            return e.group;
        case Count:
            return e.count;
        case Collapsed:
            return e.collapsed;
        case Favorite:
            return e.favorite;
        }
        return {};
    }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{IsHeader, "isHeader"}, {GameId, "gameId"},       {Title, "title"},       {Group, "group"},
                {Count, "count"},       {Collapsed, "collapsed"}, {Favorite, "favorite"}};
    }

    void resetTo(const QList<Entry> &next)
    {
        beginResetModel();
        rows = next;
        endResetModel();
    }
    void insert(int at, const Entry &e)
    {
        beginInsertRows({}, at, at);
        rows.insert(at, e);
        endInsertRows();
    }
    void insertMany(int at, const QList<Entry> &list)
    {
        beginInsertRows({}, at, at + int(list.size()) - 1);
        for (qsizetype i = 0; i < list.size(); ++i)
            rows.insert(at + i, list.at(i));
        endInsertRows();
    }
    void remove(int at)
    {
        beginRemoveRows({}, at, at);
        rows.removeAt(at);
        endRemoveRows();
    }
    void change(int at, const std::function<void(Entry &)> &edit)
    {
        edit(rows[at]);
        emit dataChanged(index(at), index(at));
    }
};

Entry header(const QString &group, int count, bool collapsed = false)
{
    return {true, group, group, count, collapsed, false};
}

QList<Entry> games(const QString &group, int n)
{
    QList<Entry> out;
    for (int i = 0; i < n; ++i)
        out.append({false, group + QString::number(i), group, 0, false, false});
    return out;
}

QList<Entry> grouped(const QList<std::pair<QString, int>> &groups)
{
    QList<Entry> out;
    for (const auto &[group, n] : groups) {
        out.append(header(group, n));
        out.append(games(group, n));
    }
    return out;
}

// "#group" for a header, the game ids on a cover line joined by commas.
QStringList describe(const GridLines &lines)
{
    QStringList out;
    for (int i = 0; i < lines.rowCount(); ++i) {
        const QModelIndex index = lines.index(i);
        if (index.data(GridLines::IsHeaderRole).toBool()) {
            out.append(u'#' + index.data(GridLines::GroupRole).toString());
            continue;
        }
        QStringList ids;
        for (const QVariant &cover : index.data(GridLines::CoversRole).toList())
            ids.append(cover.toMap().value(QStringLiteral("gameId")).toString());
        out.append(ids.join(u','));
    }
    return out;
}

// The lines kept up to date by signals match lines built afresh from the same rows.
void compareFresh(const GridLines &lines, QAbstractItemModel *source)
{
    GridLines fresh;
    fresh.setColumns(lines.columns());
    fresh.setSource(source);
    QCOMPARE(describe(lines), describe(fresh));
    for (int i = 0; i < lines.rowCount(); ++i) {
        for (int role : {int(GridLines::FirstRowRole), int(GridLines::CountRole), int(GridLines::CollapsedRole),
                         int(GridLines::TitleRole), int(GridLines::PlaceRole)})
            QCOMPARE(lines.index(i).data(role), fresh.index(i).data(role));
    }
}

struct Spies
{
    explicit Spies(GridLines *lines)
        : inserted(lines, &QAbstractItemModel::rowsInserted)
        , removed(lines, &QAbstractItemModel::rowsRemoved)
        , reset(lines, &QAbstractItemModel::modelReset)
        , changed(lines, &QAbstractItemModel::dataChanged)
    {
    }
    QSignalSpy inserted, removed, reset, changed;
    void clear()
    {
        inserted.clear();
        removed.clear();
        reset.clear();
        changed.clear();
    }
};

} // namespace

class LibraryGridLinesTest : public LibraryTestBase
{
    Q_OBJECT

private slots:
    void mapping();
    void shortLines();
    void collapsedGroups();
    void columnsChange();
    void updatesWithoutReset();
    void duplicatesFromGroupByCollection();
};

void LibraryGridLinesTest::mapping()
{
    FakeRows rows;
    rows.rows = grouped({{"a", 5}, {"b", 2}});
    GridLines lines;
    lines.setColumns(3);
    lines.setSource(&rows);
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1,a2", "a3,a4", "#b", "b0,b1"}));

    // Row to line and column: a header is a line of its own, with no column.
    QCOMPARE(lines.lineOfRow(0), 0);
    QCOMPARE(lines.columnOfRow(0), -1);
    QCOMPARE(lines.lineOfRow(1), 1);
    QCOMPARE(lines.columnOfRow(1), 0);
    QCOMPARE(lines.lineOfRow(5), 2);
    QCOMPARE(lines.columnOfRow(5), 1);
    QCOMPARE(lines.lineOfRow(6), 3);
    QCOMPARE(lines.lineOfRow(8), 4);
    QCOMPARE(lines.columnOfRow(8), 1);
    QCOMPARE(lines.lineOfRow(-1), -1);
    QCOMPARE(lines.lineOfRow(9), -1);
    QCOMPARE(lines.columnOfRow(9), -1);

    // Line and column to row.
    QCOMPARE(lines.rowAt(1, 2), 3);
    QCOMPARE(lines.rowAt(0, 0), -1);
    QCOMPARE(lines.rowAt(5, 0), -1);
    QCOMPARE(lines.rowAt(-1, 0), -1);
    for (int row = 0; row < rows.rowCount(); ++row) {
        if (rows.rows.at(row).header)
            continue;
        QCOMPARE(lines.rowAt(lines.lineOfRow(row), lines.columnOfRow(row)), row);
    }

    // What a line carries: a header's group, name and count; a cover line's first row, count and covers.
    const QModelIndex first = lines.index(0);
    QCOMPARE(first.data(GridLines::TitleRole).toString(), QStringLiteral("A"));
    QCOMPARE(first.data(GridLines::CountRole).toInt(), 5);
    QCOMPARE(first.data(GridLines::FirstRowRole).toInt(), 0);
    QVERIFY(first.data(GridLines::CoversRole).toList().isEmpty());
    const QModelIndex second = lines.index(2);
    QCOMPARE(second.data(GridLines::GroupRole).toString(), QStringLiteral("a"));
    QCOMPARE(second.data(GridLines::FirstRowRole).toInt(), 4);
    QCOMPARE(second.data(GridLines::CountRole).toInt(), 2);
    // Its place in its group, which a reflow keeps while the lines before the group come and go.
    QCOMPARE(second.data(GridLines::PlaceRole).toInt(), 1);
    QCOMPARE(first.data(GridLines::PlaceRole).toInt(), -1);
    QCOMPARE(lines.index(4).data(GridLines::PlaceRole).toInt(), 0);
    const QVariantList covers = second.data(GridLines::CoversRole).toList();
    QCOMPARE(covers.size(), 2);
    QCOMPARE(covers.at(1).toMap().value(QStringLiteral("row")).toInt(), 5);
    QCOMPARE(covers.at(1).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("a4"));
    QCOMPARE(covers.at(1).toMap().value(QStringLiteral("favorite")).toBool(), false);
}

void LibraryGridLinesTest::shortLines()
{
    FakeRows rows;
    rows.rows = games(QStringLiteral("g"), 7);
    GridLines lines;
    lines.setColumns(3);
    lines.setSource(&rows);
    // No headers: one run of lines, the last one short.
    QCOMPARE(describe(lines), (QStringList{"g0,g1,g2", "g3,g4,g5", "g6"}));
    QCOMPARE(lines.index(2).data(GridLines::CountRole).toInt(), 1);
    // Down from a longer line lands on the short line's last cover.
    QCOMPARE(lines.rowAt(2, lines.columnOfRow(5)), 6);

    // Each group starts a new line, however much room the line above has.
    rows.resetTo(grouped({{"a", 1}, {"b", 4}, {"c", 3}}));
    QCOMPARE(describe(lines), (QStringList{"#a", "a0", "#b", "b0,b1,b2", "b3", "#c", "c0,c1,c2"}));
    compareFresh(lines, &rows);

    // An empty source has no lines.
    rows.resetTo({});
    QCOMPARE(lines.rowCount(), 0);
    QCOMPARE(lines.lineOfRow(0), -1);
}

void LibraryGridLinesTest::collapsedGroups()
{
    FakeRows rows;
    rows.rows = {header(QStringLiteral("a"), 5, true)};
    rows.rows.append(header(QStringLiteral("b"), 2));
    rows.rows.append(games(QStringLiteral("b"), 2));
    GridLines lines;
    lines.setColumns(3);
    lines.setSource(&rows);
    // A collapsed group is its header alone, which still counts its games.
    QCOMPARE(describe(lines), (QStringList{"#a", "#b", "b0,b1"}));
    QCOMPARE(lines.index(0).data(GridLines::CollapsedRole).toBool(), true);
    QCOMPARE(lines.index(0).data(GridLines::CountRole).toInt(), 5);
    QCOMPARE(lines.index(1).data(GridLines::CollapsedRole).toBool(), false);
    QCOMPARE(lines.lineOfRow(1), 1);

    // Expanding it as Library does: its games inserted, then the header's collapsed state changed.
    Spies spies(&lines);
    rows.insertMany(1, games(QStringLiteral("a"), 5));
    rows.change(0, [](Entry &e) { e.collapsed = false; });
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1,a2", "a3,a4", "#b", "b0,b1"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.inserted.count(), 1);
    QCOMPARE(spies.inserted.first().at(1).toInt(), 1);
    QCOMPARE(spies.inserted.first().at(2).toInt(), 2);
    QCOMPARE(lines.index(0).data(GridLines::CollapsedRole).toBool(), false);
    QVERIFY(std::any_of(spies.changed.cbegin(), spies.changed.cend(),
                        [](const QList<QVariant> &args) { return args.at(0).toModelIndex().row() == 0; }));
    compareFresh(lines, &rows);

    // Collapsing it again removes its cover lines.
    spies.clear();
    rows.change(0, [](Entry &e) { e.collapsed = true; });
    for (int i = 0; i < 5; ++i)
        rows.remove(1);
    QCOMPARE(describe(lines), (QStringList{"#a", "#b", "b0,b1"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(lines.index(0).data(GridLines::CollapsedRole).toBool(), true);
    compareFresh(lines, &rows);
}

void LibraryGridLinesTest::columnsChange()
{
    FakeRows rows;
    rows.rows = grouped({{"a", 5}, {"b", 2}});
    GridLines lines;
    lines.setColumns(3);
    lines.setSource(&rows);
    const QPersistentModelIndex headerB = lines.index(3);
    const QPersistentModelIndex firstA = lines.index(1);
    Spies spies(&lines);
    QSignalSpy columns(&lines, &GridLines::columnsChanged);

    // Narrower: a line more at the end of a, everything else stays the same line.
    lines.setColumns(2);
    QCOMPARE(columns.count(), 1);
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1", "a2,a3", "a4", "#b", "b0,b1"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.removed.count(), 0);
    QCOMPARE(spies.inserted.count(), 1);
    QCOMPARE(spies.inserted.first().at(1).toInt(), 3);
    QCOMPARE(headerB.row(), 4);
    QCOMPARE(firstA.row(), 1);
    QCOMPARE(lines.lineOfRow(6), 4);
    QCOMPARE(lines.lineOfRow(5), 3);
    QCOMPARE(lines.columnOfRow(5), 0);
    compareFresh(lines, &rows);

    // Wider: a's lines fold into one, the line that held a2 and a3 goes.
    spies.clear();
    lines.setColumns(5);
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1,a2,a3,a4", "#b", "b0,b1"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.inserted.count(), 0);
    QCOMPARE(spies.removed.count(), 1);
    QCOMPARE(spies.removed.first().at(1).toInt(), 2);
    QCOMPARE(spies.removed.first().at(2).toInt(), 3);
    QCOMPARE(headerB.row(), 2);
    QCOMPARE(firstA.row(), 1);
    compareFresh(lines, &rows);

    // The same count again is no change; less than one column is one.
    spies.clear();
    lines.setColumns(5);
    QCOMPARE(spies.changed.count(), 0);
    lines.setColumns(0);
    QCOMPARE(lines.columns(), 1);
    QCOMPARE(lines.rowCount(), 2 + 5 + 2);
}

void LibraryGridLinesTest::updatesWithoutReset()
{
    FakeRows rows;
    rows.rows = grouped({{"a", 3}, {"b", 1}});
    GridLines lines;
    lines.setColumns(3);
    lines.setSource(&rows);
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1,a2", "#b", "b0"}));
    Spies spies(&lines);

    // A game joining a group: the line it lands on changes and the overflow is one new line.
    rows.insert(2, {false, QStringLiteral("new"), QStringLiteral("a"), 0, false, false});
    rows.change(0, [](Entry &e) { e.count = 4; });
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,new,a1", "a2", "#b", "b0"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.removed.count(), 0);
    QCOMPARE(spies.inserted.count(), 1);
    QCOMPARE(spies.inserted.first().at(1).toInt(), 2);
    QCOMPARE(lines.index(0).data(GridLines::CountRole).toInt(), 4);
    const auto changedLines = [&spies] {
        QList<int> out;
        for (const QList<QVariant> &args : std::as_const(spies.changed)) {
            for (int i = args.at(0).toModelIndex().row(); i <= args.at(1).toModelIndex().row(); ++i)
                out.append(i);
        }
        return out;
    };
    QVERIFY(changedLines().contains(1));
    QVERIFY(changedLines().contains(0));
    QVERIFY(changedLines().contains(4)); // b's line moved down a row
    compareFresh(lines, &rows);

    // It leaving again.
    spies.clear();
    rows.remove(2);
    QCOMPARE(describe(lines), (QStringList{"#a", "a0,a1,a2", "#b", "b0"}));
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.inserted.count(), 0);
    QCOMPARE(spies.removed.count(), 1);
    QCOMPARE(spies.removed.first().at(1).toInt(), 2);
    compareFresh(lines, &rows);

    // A game's data changing reaches the line it is on, and only that one.
    spies.clear();
    rows.change(3, [](Entry &e) { e.favorite = true; });
    QCOMPARE(spies.changed.count(), 1);
    QCOMPARE(changedLines(), QList<int>{1});
    QCOMPARE(lines.index(1).data(GridLines::CoversRole).toList().at(2).toMap().value("favorite").toBool(), true);

    // A source reset to the same rows changes data only; to other rows it inserts and removes lines, never resets.
    spies.clear();
    rows.resetTo(rows.rows);
    QCOMPARE(spies.reset.count(), 0);
    QCOMPARE(spies.inserted.count(), 0);
    QCOMPARE(spies.removed.count(), 0);
    QVERIFY(spies.changed.count() > 0);
    spies.clear();
    rows.resetTo(grouped({{"b", 1}, {"c", 7}}));
    QCOMPARE(describe(lines), (QStringList{"#b", "b0", "#c", "c0,c1,c2", "c3,c4,c5", "c6"}));
    QCOMPARE(spies.reset.count(), 0);
    compareFresh(lines, &rows);

    // A source that goes away leaves no lines.
    {
        FakeRows gone;
        gone.rows = games(QStringLiteral("x"), 4);
        lines.setSource(&gone);
        QCOMPARE(lines.rowCount(), 2);
    }
    QCOMPARE(lines.rowCount(), 0);
    QCOMPARE(lines.source(), nullptr);
}

void LibraryGridLinesTest::duplicatesFromGroupByCollection()
{
    auto library = openLibrary();
    library->setGridView(false);
    Collection one;
    one.id = QStringLiteral("one");
    one.name = QStringLiteral("One");
    one.added = {"switch-pikmin-4", "switch-metroid-dread"};
    Collection two;
    two.id = QStringLiteral("two");
    two.name = QStringLiteral("Two");
    two.added = {"switch-pikmin-4"};
    QCOMPARE(library->store().setCollection(one), QString());
    QCOMPARE(library->store().setCollection(two), QString());
    library->setGroupBy(QStringLiteral("collection"));

    GridLines lines;
    lines.setColumns(4);
    lines.setSource(library.get());
    const auto coverCount = [&lines] {
        int covers = 0;
        for (int i = 0; i < lines.rowCount(); ++i)
            covers += int(lines.index(i).data(GridLines::CoversRole).toList().size());
        return covers;
    };
    int gameRows = 0;
    for (int row = 0; row < library->rowCount(); ++row)
        gameRows += library->index(row).data(Library::IsHeaderRole).toBool() ? 0 : 1;
    QCOMPARE(coverCount(), gameRows);
    QCOMPARE(gameRows, library->gameCount() - library->notInstalledHidden() + 1);

    // The game in both collections is a cover in each group's lines, each mapping back to its own row.
    const QString both = QStringLiteral("switch-pikmin-4");
    const QList<int> copies = library->rowsOfGame(both);
    QCOMPARE(copies.size(), 2);
    QStringList groups;
    for (int row : copies) {
        const int line = lines.lineOfRow(row);
        QVERIFY(line >= 0);
        QCOMPARE(lines.rowAt(line, lines.columnOfRow(row)), row);
        groups.append(lines.index(line).data(GridLines::GroupRole).toString());
        const QVariantMap cover =
            lines.index(line).data(GridLines::CoversRole).toList().at(lines.columnOfRow(row)).toMap();
        QCOMPARE(cover.value(QStringLiteral("gameId")).toString(), both);
        QCOMPARE(cover.value(QStringLiteral("row")).toInt(), row);
    }
    QCOMPARE(groups, (QStringList{"one", "two"}));
    QVERIFY(lines.lineOfRow(copies.at(0)) != lines.lineOfRow(copies.at(1)));
    compareFresh(lines, library.get());

    // In the grid, at its own Group by None, each game is one cover; the lines follow without a reset.
    QSignalSpy reset(&lines, &QAbstractItemModel::modelReset);
    library->setGridView(true);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(coverCount(), library->gameCount() - library->notInstalledHidden());
    QCOMPARE(lines.rowCount(), (library->gameCount() - library->notInstalledHidden() + 3) / 4);
    QCOMPARE(lines.lineOfRow(library->rowsOfGame(both).constFirst()) >= 0, true);
    compareFresh(lines, library.get());
}

QTEST_GUILESS_MAIN(LibraryGridLinesTest)

#include "library_gridlines_test.moc"
