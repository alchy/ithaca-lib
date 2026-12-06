// @component cmake-tests
// @purpose   Program sestaveny pres ithaca_add_executable(GUI DEPS <knihovna nad ithaca::gui>): linkuje se bez zdvojenych knihoven.
// @depends   core
#include "gui_app_lib.h"

#include <ithaca/core/version.h>

int main() { return guiAppLibValue() == 42 ? 0 : 1; }
