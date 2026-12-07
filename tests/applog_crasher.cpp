// Installs AppLog and dies, for applog_test:
// applog_crasher <segfault|overflow|fatal|cut-segfault|cut-fatal|exit-segfault> [log folder]
#include "applog.h"

#include <QCoreApplication>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/prctl.h>

namespace {
[[gnu::noinline]] void writeNowhere()
{
    int *volatile nowhere = nullptr;
    *nowhere = 1;
}

[[gnu::noinline]] int recurse(int depth)
{
    volatile char frame[4096];
    frame[0] = static_cast<char>(depth);
    // Never false; it keeps the compiler from seeing an endless recursion.
    if (frame[0] == static_cast<char>(depth))
        return recurse(depth + 1) + frame[0];
    return 0;
}

void crashWhileExiting()
{
    qWarning("said while exiting");
    writeNowhere();
}
}

int main(int argc, char *argv[])
{
    // These crashes are meant: no core dump, and no crash notification from the desktop.
    prctl(PR_SET_DUMPABLE, 0);

    QCoreApplication::setApplicationName(QStringLiteral("lattis"));
    const QCoreApplication app(argc, argv);
    const char *how = argc > 1 ? argv[1] : "";
    const bool cut = std::strncmp(how, "cut-", 4) == 0;
    AppLog::install({argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString(), cut ? 2000 : AppLog::kMaxBytes});
    std::puts(qPrintable(AppLog::currentFile()));
    std::fflush(stdout);

    if (cut) {
        for (int i = 0; i < 100; ++i)
            qWarning("a line that fills the file up %d", i);
        how += 4;
    }
    if (std::strcmp(how, "exit-segfault") == 0) {
        AppLog::finish(0);
        std::atexit(crashWhileExiting);
        return 0;
    }
    if (std::strcmp(how, "segfault") == 0)
        writeNowhere();
    else if (std::strcmp(how, "overflow") == 0)
        return recurse(0);
    else if (std::strcmp(how, "fatal") == 0)
        qFatal("the helper gave up");
    return 2;
}
