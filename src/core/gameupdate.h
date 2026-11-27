#pragma once

#include <QtGlobal>

// See docs/code/core.md.
enum class GameUpdate : qint8 { None, Waiting, Downloading, Paused, Queued };