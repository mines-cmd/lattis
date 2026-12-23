#pragma once

#include "applog.h"

#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>

#include <functional>
#include <utility>

// See docs/code/core.md.
template<typename Function, typename... Args>
auto runLogged(QThreadPool *pool, Function &&function, Args &&...args)
{
    return QtConcurrent::run(pool, [function = std::forward<Function>(function),
                                    ... args = std::forward<Args>(args)]() mutable {
        AppLog::prepareThread();
        return std::invoke(std::move(function), std::move(args)...);
    });
}

template<typename Function, typename... Args>
auto runLogged(Function &&function, Args &&...args)
{
    return runLogged(QThreadPool::globalInstance(), std::forward<Function>(function), std::forward<Args>(args)...);
}
