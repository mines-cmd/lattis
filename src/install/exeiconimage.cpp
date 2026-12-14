#include "exeiconimage.h"

#include "library/peicon.h"

#include <QUrl>

ExeIconImageProvider::ExeIconImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
{
}

QImage ExeIconImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int side = qMax(requestedSize.width(), requestedSize.height());
    const QImage image = PeIcon::load(QUrl::fromPercentEncoding(id.toUtf8()), side > 0 ? side : 64);
    if (size)
        *size = image.size();
    return image;
}
