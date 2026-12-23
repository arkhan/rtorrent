#include "config.h"

#include <algorithm>
#include <unistd.h>

#include "command_helpers.h"

// Kept apart, as <term.h> defines macros for many common names.
#if !defined(HAVE_NO_NCURSES)
#include <curses.h>
#include <term.h>
#endif

#if !defined(HAVE_NO_NCURSES)

// Loads the terminfo entry when ncurses is not running yet, as the config files
// are read before the screen is set up.
static bool
load_terminal() {
  int error = 0;

  return cur_term != nullptr || setupterm(nullptr, STDOUT_FILENO, &error) == OK;
}

int
terminal_colors() {
  return load_terminal() ? std::max(tigetnum("colors"), 0) : 0;
}

bool
terminal_can_change_color() {
  return load_terminal() && tigetflag("ccc") > 0;
}

#else

int  terminal_colors()           { return 0; }
bool terminal_can_change_color() { return false; }

#endif
