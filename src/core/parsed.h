#pragma once

#include <QStringList>

// See docs/code/core.md.
template<typename T>
struct Parsed
{
    bool ok = false;
    T value{};
    QStringList warnings;
};
