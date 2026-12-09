#pragma once

#include <QString>

// See docs/code/core.md.
namespace AppPaths {
QString dataDir();
// Where the data dir is a link to a place that isn't there (its drive isn't connected): that place. Empty
// when it is a folder or a working link; costs one lstat then, and a stat for a link.
QString missingTarget(const QString &dataDir);
// A scratch library in the runtime dir for a run whose data dir is missing; `missing` names the place it stands in for.
QString temporaryLibrary(const QString &missing);
// From here on dataDir() answers `dir`, and missingLibrary() `missing`. Only for a run on a temporary library.
void useTemporaryLibrary(const QString &dir, const QString &missing);
// The place the library is missing from, when this run is on a temporary one; empty otherwise.
QString missingLibrary();
QString cacheDir();
QString stateDir();
QString toolsDir();
QString dataDirKey(const QString &dataDir);
}
