#pragma once

#include <QQuickImageProvider>

// image://exeicon/<percent-encoded path of a Windows program>: the icon in its resources (PeIcon), nothing when it
// has none. See docs/code/library.md.
class ExeIconImageProvider : public QQuickImageProvider
{
public:
    ExeIconImageProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
