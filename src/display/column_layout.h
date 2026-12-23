#ifndef RTORRENT_DISPLAY_COLUMN_LAYOUT_H
#define RTORRENT_DISPLAY_COLUMN_LAYOUT_H

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Parsing for the 'columns' download list layout, kept free of ncurses windows.
namespace display {

// A 'ui.column.render' key: "sort:[?]width[Ccolor/length...]:title".
struct ColumnKey {
  int         index{};
  bool        sacrificial{}; // '?' columns are dropped on narrow terminals
  int         width{};
  std::string color;
  std::string title;
};

// What the dynamic color codes (C70 - C96) of a row depend on.
struct ColumnState {
  bool        done{};
  bool        open{};
  bool        active{};
  bool        downloading{}; // down rate above zero
  bool        uploading{};
  int         priority{};
  int64_t     ratio{};       // scaled by 1000
  int         progress{};    // scaled by 1000
  int64_t     unsafe_data{};
  std::string throttle;
  std::string message;
};

typedef std::vector<std::pair<int, int>> color_segments; // {ColorKind, length}

bool           parse_column_key(const std::string& key, ColumnKey* column);
int            ratio_color(int64_t ratio);
color_segments parse_column_colors(const std::string& spec, const ColumnState& state);

// Cuts a utf-8 text to at most 'columns' terminal cells.
std::string    truncate_columns(const std::string& text, int columns);

// Column indexes hidden with 'ui.column.hide'.
std::set<int>& hidden_columns();

// Views drawn with the 'columns' layout, toggled with 'view.collapsed.toggle'.
std::set<std::string>& collapsed_views();

// The color spec of the cell being drawn, 'ui.canvas_color'.
std::string&   canvas_color();

}

#endif
