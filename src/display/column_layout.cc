#include "config.h"

#include "display/column_layout.h"

#include <algorithm>
#include <cstdlib>
#include <cwchar>

#include "display/color_map.h"

namespace display {

namespace {

// Reads a number and advances 'pos', which stays put when there is none.
bool
read_number(const char*& pos, int* value) {
  char* end = nullptr;
  auto  result = std::strtol(pos, &end, 10);

  if (end == pos || result < 0 || result > 9999)
    return false;

  *value = result;
  pos    = end;
  return true;
}

// The fixed color lists behind the time columns, depending on the row state.
const char*
expand_time_color(int code, const ColumnState& state) {
  static constexpr const char* down = "C28/4C27/1";           // leeching + incomplete
  static constexpr const char* seed = "C24/4C23/1";           // seeding + complete
  static constexpr const char* done = "C21/1C24/1C21/2C24/1"; // info + seeding
  static constexpr const char* part = "C21/1C27/1C21/2C27/1"; // info + incomplete
  static constexpr const char* queu = "C21/1C26/1C21/2C26/1"; // info + queued
  static constexpr const char* eta  = "C21/1C28/1C21/2C28/1"; // info + leeching
  static constexpr const char* xfer = "C21/1C13/1C21/2C13/1"; // info + progress60

  switch (code) {
  case 70: return state.uploading ? seed : queu;
  case 73: return state.done ? xfer : eta;
  case 90: return state.done ? done : state.downloading ? down : part;
  case 96: return state.uploading ? seed : state.done ? done : part;
  default: return nullptr;
  }
}

// Maps the single color dynamic codes, other codes are color indexes already.
int
resolve_color(int code, const ColumnState& state) {
  switch (code) {
  case 71: {
    static constexpr int colors[] = {RCOLOR_PROGRESS100, RCOLOR_PROGRESS80, RCOLOR_PROGRESS40};
    return colors[std::clamp<int64_t>(state.unsafe_data, 0, 2)];
  }
  case 72:
    if (state.throttle.empty())
      return RCOLOR_PROGRESS0;

    return state.throttle == "NULL" ? RCOLOR_PROGRESS100 : state.throttle == "slowup" ? RCOLOR_PROGRESS60 : RCOLOR_PROGRESS20;
  case 91: {
    static constexpr int colors[] = {RCOLOR_PROGRESS0, RCOLOR_PROGRESS60, RCOLOR_INFO, RCOLOR_PROGRESS120};
    return colors[std::clamp(state.priority, 0, 3)];
  }
  case 92:
    return !state.open ? RCOLOR_PROGRESS0 : state.active ? RCOLOR_PROGRESS100 : RCOLOR_PROGRESS80;
  case 93:
    return ratio_color(state.ratio);
  case 94:
    return ratio_color(state.progress);
  case 95:
    if (state.message.find("no data") != std::string::npos)
      return RCOLOR_PROGRESS0;

    return !state.message.empty() && state.message.find("Tried all trackers") == std::string::npos ? RCOLOR_ALARM : RCOLOR_INFO;
  default:
    return code > 0 && code < RCOLOR_MAX ? code : RCOLOR_ALARM;
  }
}

void
append_colors(const char* pos, const ColumnState& state, color_segments* result) {
  while (*pos == 'C') {
    int code = 0;

    if (!read_number(++pos, &code) || *pos != '/')
      return;

    // The dynamic lists only hold static codes, so this does not recurse twice.
    const char* expanded = expand_time_color(code, state);
    int         length   = 0;

    if (!read_number(++pos, &length))
      return;

    if (expanded != nullptr)
      append_colors(expanded, state, result);
    else if (length != 0)
      result->emplace_back(resolve_color(code, state), length);
  }
}

}

bool
parse_column_key(const std::string& key, ColumnKey* column) {
  const char* pos = key.c_str();

  if (!read_number(pos, &column->index) || *pos++ != ':')
    return false;

  column->sacrificial = *pos == '?';

  if (column->sacrificial)
    pos++;

  if (!read_number(pos, &column->width))
    return false;

  const char* color = pos;

  while (*pos != '\0' && *pos != ':')
    pos++;

  if (*pos != ':' || (pos != color && *color != 'C'))
    return false;

  column->color.assign(color, pos);
  column->title.assign(pos + 1);
  return true;
}

// Ratios are scaled by 1000, and anything from 1.2 up gets the last color.
int
ratio_color(int64_t ratio) {
  return RCOLOR_PROGRESS0 + std::min<int64_t>(6, std::clamp<int64_t>(ratio, 0, 1200) * 6 / 1200);
}

color_segments
parse_column_colors(const std::string& spec, const ColumnState& state) {
  color_segments result;
  append_colors(spec.c_str(), state, &result);
  return result;
}

std::string
truncate_columns(const std::string& text, int columns) {
  std::mbstate_t state{};
  size_t         pos  = 0;
  int            used = 0;

  while (pos < text.size()) {
    wchar_t glyph;
    size_t  length = std::mbrtowc(&glyph, text.data() + pos, text.size() - pos, &state);
    int     width  = 1;

    // Bytes that do not decode count as one cell each.
    if (length == 0 || length == static_cast<size_t>(-1) || length == static_cast<size_t>(-2)) {
      length = 1;
      state  = std::mbstate_t{};
    } else {
      width = std::max(::wcwidth(glyph), 0);
    }

    if (used + width > columns)
      break;

    used += width;
    pos  += length;
  }

  return text.substr(0, pos);
}

std::set<int>&
hidden_columns() {
  static std::set<int> columns;
  return columns;
}

std::set<std::string>&
collapsed_views() {
  static std::set<std::string> views;
  return views;
}

std::string&
canvas_color() {
  static std::string color;
  return color;
}

}
