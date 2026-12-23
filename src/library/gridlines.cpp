#include "gridlines.h"

#include <QHash>

#include <algorithm>

namespace {

constexpr const char *kCoverRoleNames[] = {"gameId",       "title", "installed", "hidden",  "updating",
                                           "favorite",     "hue",   "coverUrl",  "platformIcon",
                                           "sortValue",    "isNew"};

} // namespace

QString GridLines::Line::identity() const
{
    // A cover line is known by its place in its group, so a reflow keeps the line (and its delegate) and changes
    // only what is on it.
    if (header)
        return u'#' + section;
    return QStringLiteral("@%1\x1f%2").arg(section).arg(index);
}

GridLines::GridLines(QObject *parent)
    : QAbstractListModel(parent)
{
}

void GridLines::setSource(QAbstractItemModel *source)
{
    if (source == m_source)
        return;
    for (const QMetaObject::Connection &c : std::as_const(m_connections))
        disconnect(c);
    m_connections.clear();
    m_source = source;
    if (m_source) {
        const auto structural = [this] { update(false); };
        m_connections = {
            connect(m_source, &QAbstractItemModel::modelReset, this,
                    [this] {
                        findRoles();
                        update(true);
                    }),
            connect(m_source, &QAbstractItemModel::rowsInserted, this, structural),
            connect(m_source, &QAbstractItemModel::rowsRemoved, this, structural),
            connect(m_source, &QAbstractItemModel::rowsMoved, this, structural),
            connect(m_source, &QAbstractItemModel::layoutChanged, this, [this] { update(true); }),
            connect(m_source, &QAbstractItemModel::dataChanged, this, &GridLines::sourceDataChanged),
            connect(m_source, &QObject::destroyed, this, [this] { update(true); }),
        };
    }
    findRoles();
    update(true);
    emit sourceChanged();
}

void GridLines::setColumns(int columns)
{
    columns = std::max(1, columns);
    if (columns == m_columns)
        return;
    m_columns = columns;
    update(false);
    emit columnsChanged();
}

void GridLines::findRoles()
{
    m_isHeaderRole = m_groupRole = m_titleRole = m_countRole = m_collapsedRole = m_gameIdRole = -1;
    m_coverRoles.clear();
    if (!m_source)
        return;
    const QHash<int, QByteArray> names = m_source->roleNames();
    const auto roleOf = [&names](const QByteArray &name) { return names.key(name, -1); };
    m_isHeaderRole = roleOf("isHeader");
    m_groupRole = roleOf("group");
    m_titleRole = roleOf("title");
    m_countRole = roleOf("count");
    m_collapsedRole = roleOf("collapsed");
    m_gameIdRole = roleOf("gameId");
    for (const char *name : kCoverRoleNames) {
        const int role = roleOf(name);
        if (role >= 0)
            m_coverRoles.append({name, role});
    }
}

QVariant GridLines::sourceData(int row, int role) const
{
    if (!m_source || role < 0 || row < 0 || row >= m_source->rowCount())
        return {};
    return m_source->index(row, 0).data(role);
}

QList<GridLines::Line> GridLines::computeLines() const
{
    QList<Line> out;
    if (!m_source)
        return out;
    const int rows = m_source->rowCount();
    const auto isHeader = [this](int row) { return sourceData(row, m_isHeaderRole).toBool(); };
    QString section;
    int index = 0;
    int row = 0;
    while (row < rows) {
        Line line;
        line.firstRow = row;
        if (isHeader(row)) {
            line.header = true;
            line.section = sourceData(row, m_groupRole).toString();
            line.count = sourceData(row, m_countRole).toInt();
            line.collapsed = sourceData(row, m_collapsedRole).toBool();
            line.title = sourceData(row, m_titleRole).toString();
            section = line.section;
            index = 0;
            out.append(line);
            ++row;
            continue;
        }
        line.section = section;
        line.index = index++;
        while (row < rows && line.count < m_columns && !isHeader(row)) {
            line.keys.append(sourceData(row, m_gameIdRole).toString());
            ++line.count;
            ++row;
        }
        out.append(line);
    }
    return out;
}

void GridLines::update(bool sourceReset)
{
    const QList<Line> next = computeLines();

    // The lines both lists have, in the same order: a greedy increasing run, which is all of them unless groups
    // swapped places.
    QHash<QString, int> oldAt;
    oldAt.reserve(m_lines.size());
    for (qsizetype i = 0; i < m_lines.size(); ++i)
        oldAt.insert(m_lines.at(i).identity(), int(i));
    QList<bool> keptOld(m_lines.size(), false);
    QList<bool> keptNew(next.size(), false);
    int last = -1;
    for (qsizetype j = 0; j < next.size(); ++j) {
        const auto it = oldAt.constFind(next.at(j).identity());
        if (it != oldAt.cend() && *it > last) {
            keptOld[*it] = true;
            keptNew[j] = true;
            last = *it;
        }
    }

    for (qsizetype i = m_lines.size() - 1; i >= 0;) {
        if (keptOld.at(i)) {
            --i;
            continue;
        }
        const qsizetype end = i;
        while (i >= 0 && !keptOld.at(i))
            --i;
        beginRemoveRows({}, int(i + 1), int(end));
        m_lines.remove(i + 1, end - i);
        endRemoveRows();
    }
    for (qsizetype j = 0; j < next.size();) {
        if (keptNew.at(j)) {
            ++j;
            continue;
        }
        const qsizetype start = j;
        while (j < next.size() && !keptNew.at(j))
            ++j;
        beginInsertRows({}, int(start), int(j - 1));
        for (qsizetype k = start; k < j; ++k)
            m_lines.insert(k, next.at(k));
        endInsertRows();
    }

    if (sourceReset) {
        m_lines = next;
        if (!m_lines.isEmpty())
            emit dataChanged(index(0), index(int(m_lines.size()) - 1));
        m_headersBefore.clear();
        emit linesChanged();
        return;
    }
    for (qsizetype i = 0; i < m_lines.size();) {
        if (m_lines.at(i) == next.at(i)) {
            ++i;
            continue;
        }
        const qsizetype start = i;
        while (i < m_lines.size() && !(m_lines.at(i) == next.at(i))) {
            m_lines[i] = next.at(i);
            ++i;
        }
        emit dataChanged(index(int(start)), index(int(i - 1)));
    }
    m_headersBefore.clear();
    emit linesChanged();
}

void GridLines::sourceDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight)
{
    const int first = lineOfRow(topLeft.row());
    const int lastLine = lineOfRow(bottomRight.row());
    if (first < 0 || lastLine < first)
        return;
    for (int i = first; i <= lastLine; ++i) {
        Line &line = m_lines[i];
        if (line.header) {
            line.count = sourceData(line.firstRow, m_countRole).toInt();
            line.collapsed = sourceData(line.firstRow, m_collapsedRole).toBool();
            line.title = sourceData(line.firstRow, m_titleRole).toString();
        } else {
            for (int k = 0; k < line.count; ++k)
                line.keys[k] = sourceData(line.firstRow + k, m_gameIdRole).toString();
        }
    }
    emit dataChanged(index(first), index(lastLine));
}

int GridLines::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_lines.size());
}

QVariantList GridLines::covers(const Line &line) const
{
    QVariantList out;
    out.reserve(line.count);
    for (int row = line.firstRow; row < line.firstRow + line.count; ++row) {
        QVariantMap cover{{QStringLiteral("row"), row}};
        for (const auto &[name, role] : m_coverRoles)
            cover.insert(QString::fromLatin1(name), sourceData(row, role));
        out.append(cover);
    }
    return out;
}

QVariant GridLines::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Line &line = m_lines.at(index.row());
    switch (role) {
    case IsHeaderRole:
        return line.header;
    case GroupRole:
        return line.section;
    case TitleRole:
        return line.title;
    case CountRole:
        return line.count;
    case CollapsedRole:
        return line.collapsed;
    case FirstRowRole:
        return line.firstRow;
    case CoversRole:
        return line.header ? QVariantList() : covers(line);
    case PlaceRole:
        return line.index;
    }
    return {};
}

QHash<int, QByteArray> GridLines::roleNames() const
{
    return {
        {IsHeaderRole, "isHeader"}, {GroupRole, "group"},       {TitleRole, "title"},   {CountRole, "count"},
        {CollapsedRole, "collapsed"}, {FirstRowRole, "firstRow"}, {CoversRole, "covers"},
        {PlaceRole, "place"},
    };
}

int GridLines::lineOfRow(int row) const
{
    if (row < 0 || m_lines.isEmpty())
        return -1;
    const auto after = std::upper_bound(m_lines.cbegin(), m_lines.cend(), row,
                                        [](int r, const Line &line) { return r < line.firstRow; });
    if (after == m_lines.cbegin())
        return -1;
    const auto line = std::prev(after);
    const int span = line->header ? 1 : line->count;
    return row < line->firstRow + span ? int(line - m_lines.cbegin()) : -1;
}

int GridLines::columnOfRow(int row) const
{
    const int line = lineOfRow(row);
    if (line < 0 || m_lines.at(line).header)
        return -1;
    return row - m_lines.at(line).firstRow;
}

int GridLines::rowAt(int line, int column) const
{
    if (line < 0 || line >= m_lines.size() || m_lines.at(line).header)
        return -1;
    const Line &l = m_lines.at(line);
    return l.firstRow + std::clamp(column, 0, l.count - 1);
}

qreal GridLines::offsetOfLine(int line, qreal headerHeight, qreal groupGap, qreal coverHeight) const
{
    const int count = int(m_lines.size());
    line = std::clamp(line, 0, count);
    if (m_headersBefore.size() != count + 1) {
        m_headersBefore.resize(count + 1);
        m_headersBefore[0] = 0;
        for (int i = 0; i < count; ++i)
            m_headersBefore[i + 1] = m_headersBefore[i] + (m_lines.at(i).header ? 1 : 0);
    }
    const int headers = m_headersBefore.at(line);
    // Every header but one at the very top has a gap above it.
    const int gaps = headers - (line > 0 && m_lines.at(0).header ? 1 : 0);
    return headers * headerHeight + gaps * groupGap + (line - headers) * coverHeight;
}

int GridLines::lineAtOffset(qreal offset, qreal headerHeight, qreal groupGap, qreal coverHeight) const
{
    int low = 0;
    int high = int(m_lines.size()) - 1;
    while (low < high) {
        const int mid = (low + high + 1) / 2;
        if (offsetOfLine(mid, headerHeight, groupGap, coverHeight) <= offset)
            low = mid;
        else
            high = mid - 1;
    }
    return low;
}
