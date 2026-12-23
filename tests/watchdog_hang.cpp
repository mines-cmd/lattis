// Starts the watchdog and blocks the main thread, for watchdog_test:
// watchdog_hang <block seconds> <log folder>
#include "applog.h"
#include "watchdog.h"

#include <QCoreApplication>
#include <QThread>
#include <QTimer>

#include <cstdio>

int main(int argc, char *argv[])
{
    QCoreApplication::setApplicationName(QStringLiteral("lattis"));
    QCoreApplication app(argc, argv);
    const int block = argc > 1 ? QString::fromLocal8Bit(argv[1]).toInt() : 6;
    AppLog::install({argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString()});
    Watchdog::Handle watchdog;
    QTimer::singleShot(1500, [block] { QThread::sleep(block); });
    // Long enough after the block for the next tick to see the answer.
    QTimer::singleShot(1500 + block * 1000 + 2500, &app, &QCoreApplication::quit);
    const int code = app.exec();
    AppLog::finish(code);
    return code;
}
