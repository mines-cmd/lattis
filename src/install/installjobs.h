#pragma once

#include "installer.h"

#include <QLoggingCategory>

// What the Installer's files share.

Q_DECLARE_LOGGING_CATEGORY(lcInstall)

namespace InstallerParts {
std::optional<ReleaseSource> sourceOf(const QString &release, bool prereleases, QString *problem = nullptr);
QSet<QString> userFlatpaks(const Installer::Setup &setup);
}
