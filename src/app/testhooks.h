#pragma once

class QQuickWindow;
class Services;

// What the LATTIS_* variables ask of a run: a UI script, screenshots and the hooks that put the app in a state first.
namespace TestHooks {
// Call before the window's first frame.
void start(QQuickWindow *window, Services &services);
}
