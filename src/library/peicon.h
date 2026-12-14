#pragma once

#include <QImage>
#include <QString>

class QIODevice;

// See docs/code/library.md.
namespace PeIcon {
// The icon a file manager shows for a Windows program: the first icon group in its resources, the size that is the
// smallest one at least `size` wide (else the biggest). Null when the file isn't a PE file, has no icon or can't be read.
QImage load(const QString &path, int size = 64);
QImage load(QIODevice &file, int size = 64);
}
