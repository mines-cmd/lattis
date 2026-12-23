#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QPointer>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class GridLines : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QAbstractItemModel *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)

public:
    enum Role {
        IsHeaderRole = Qt::UserRole + 1,
        GroupRole,
        TitleRole,
        CountRole,
        CollapsedRole,
        FirstRowRole,
        CoversRole,
        PlaceRole,
    };

    explicit GridLines(QObject *parent = nullptr);

    QAbstractItemModel *source() const { return m_source; }
    void setSource(QAbstractItemModel *source);
    int columns() const { return m_columns; }
    void setColumns(int columns);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE int lineOfRow(int row) const;
    Q_INVOKABLE int columnOfRow(int row) const;
    Q_INVOKABLE int rowAt(int line, int column) const;
    // Where a line starts, and which line holds an offset, with every line's height known from the model: the
    // view's own estimate of both moves as lines are made.
    Q_INVOKABLE qreal offsetOfLine(int line, qreal headerHeight, qreal groupGap, qreal coverHeight) const;
    Q_INVOKABLE int lineAtOffset(qreal offset, qreal headerHeight, qreal groupGap, qreal coverHeight) const;

signals:
    void sourceChanged();
    void columnsChanged();
    void linesChanged();

private:
    struct Line
    {
        bool header = false;
        int firstRow = 0;
        int count = 0; // a header's is its source count; a cover line's the covers on it
        QString section; // the group of the header above, "" before any header
        int index = -1;  // the line's place within its section; -1 = header
        bool collapsed = false;
        QString title;
        QStringList keys; // a cover line's game ids, to tell when its covers changed

        QString identity() const;
        bool operator==(const Line &other) const = default;
    };

    QList<Line> computeLines() const;
    void update(bool sourceReset);
    void sourceDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight);
    void findRoles();
    QVariant sourceData(int row, int role) const;
    QVariantList covers(const Line &line) const;

    QPointer<QAbstractItemModel> m_source;
    QList<QMetaObject::Connection> m_connections;
    int m_columns = 1;
    QList<Line> m_lines;
    mutable QList<int> m_headersBefore; // [i] = headers among the first i lines; rebuilt when read after a change
    int m_isHeaderRole = -1;
    int m_groupRole = -1;
    int m_titleRole = -1;
    int m_countRole = -1;
    int m_collapsedRole = -1;
    int m_gameIdRole = -1;
    QList<QPair<QByteArray, int>> m_coverRoles;
};
