// What Windows needs besides the app: this one file also is the program that writes the drive, and the one that runs as administrator.
#pragma once
#include <QWindow>
#include <optional>

namespace Windows {
// Another task than the window, by the first argument:
//   --engine ARGUMENTS               the engine (engine/cli.cpp)
//   --start-from-drive DEVICE        like linux/start-from-drive, with the code on stdin
//   --elevated ARGUMENTS             this file again as administrator. Windows gives such a program no stdin or stdout of ours,
//                                    so this one stays in between. 126 when somebody refused, as pkexec does
//   --pipe NAME ARGUMENTS            the other side of that
std::optional<int> task(int argc, char **argv, int (*engine)(int argc, char **argv));
// The title bar is ours, but Windows still knows it as a window: with a shadow, round corners, and a place at the edge of the screen.
void fit();  // before the application: makes everything smaller when the screen has no room for it
void frame(QWindow *window);
bool roundCorners();  // Windows 11, which draws an edge itself
bool uefi();
bool release(const QString &device);  // \\\\.\\PhysicalDrive1: as "Safely Remove Hardware"
}
