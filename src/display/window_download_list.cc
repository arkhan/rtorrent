#include "config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <torrent/rate.h>
#include <torrent/data/download_data.h>

#include "display/color_map.h"
#include "display/column_layout.h"
#include "display/network_history.h"

#include "control.h"
#include "globals.h"
#include "core/download.h"
#include "core/view.h"
#include "display/canvas.h"
#include "display/utils.h"
#include "display/window_download_list.h"
#include "rpc/object_storage.h"
#include "rpc/parse.h"
#include "rpc/parse_commands.h"

namespace display {

WindowDownloadList::WindowDownloadList() :
    Window(new Canvas, 0, 120, 1, extent_full, extent_full) {
}

WindowDownloadList::~WindowDownloadList() {
  if (m_view != NULL)
    m_view->signal_changed().erase(m_changed_itr);

  m_view = NULL;
}

void
WindowDownloadList::set_view(core::View* l) {
  if (m_view != NULL)
    m_view->signal_changed().erase(m_changed_itr);

  m_view = l;

  if (m_view != NULL)
    m_changed_itr = m_view->signal_changed().insert(m_view->signal_changed().begin(), std::bind(&Window::mark_dirty, this));
}

// Return a pair of ints, representing a) the ncurses attributes and b) the ncurses color pair ID to use
std::pair<int, int>
WindowDownloadList::get_attr_color(core::View::iterator selected) {
  core::Download* item       = selected->get();
  unsigned long   focus_attr = selected == m_view->focus() ? m_canvas->attr_map().at(RCOLOR_FOCUS) : 0;
  int             offset     = (((selected - m_view->begin_visible()) & 1) + 1) * RCOLOR_MAX; // Determine the even/odd offset for the color pair
  bool            active     = item->is_open() && item->is_active();
  int             title_color;
  if (item->is_done() || item->data()->is_partially_done())
    title_color = (active ? item->info()->up_rate()->rate() ? RCOLOR_SEEDING : RCOLOR_COMPLETE : RCOLOR_STOPPED) + offset;
  else
    title_color = (active ? item->info()->down_rate()->rate() ? RCOLOR_LEECHING : RCOLOR_INCOMPLETE : RCOLOR_QUEUED) + offset;
  return std::make_pair(m_canvas->attr_map().at(title_color) | focus_attr, title_color);
}

int
WindowDownloadList::page_size(const std::string layout_name) {
  // Calculate the page size for torrents. This is a public method
  // because it's also used to determine the default size for page
  // up/down actions.
  int layout_height;
  if (layout_name == "full") {
    layout_height = 3;
  } else if (layout_name == "compact") {
    layout_height = 1;
  } else if (layout_name == "columns") {
    // View title, column header, the two lines about the focused download and
    // the network history when enabled.
    return std::max<int>(m_canvas->height() - 4 - (network_history().depth() != 0 ? 2 : 0), 1);
  } else {
    return 0;
  }
  return m_canvas->height() / layout_height;
}

int
WindowDownloadList::page_size() {
  return page_size(layout_name());
}

std::string
WindowDownloadList::layout_name() const {
  if (m_view != nullptr && collapsed_views().count(m_view->name()) != 0)
    return "columns";

  return rpc::call_command_string("ui.torrent_list.layout");
}

void
WindowDownloadList::redraw() {
  if (m_canvas->daemon())
    return;

  schedule_update();

  m_canvas->erase();

  if (m_view == NULL)
    return;

  m_canvas->print(0, 0, "%s", ("[View: " + m_view->name() + (m_view->get_filter_temp().is_empty() ? "" : " (filtered)") + "]").c_str());

  if (m_view->empty_visible() || m_canvas->width() < 5 || m_canvas->height() < 2)
    return;

  // show "X of Y"
  if (m_canvas->width() > 16 + 8 + m_view->name().length()) {
    int item_idx = m_view->focus() - m_view->begin_visible();
    if (item_idx == int(m_view->size()))
      m_canvas->print(m_canvas->width() - 16, 0, "[ none of %-5d]", m_view->size());
    else
      m_canvas->print(m_canvas->width() - 16, 0, "[%5d of %-5d]", item_idx + 1, m_view->size());
  }

  m_canvas->set_attr(0, 0, -1, RCOLOR_TITLE);

  const std::string layout_name = this->layout_name();

  if (layout_name == "columns") {
    redraw_columns();
    return;
  }

  typedef std::pair<core::View::iterator, core::View::iterator> Range;

  Range range = advance_bidirectional(m_view->begin_visible(),
                                      m_view->focus() != m_view->end_visible() ? m_view->focus() : m_view->begin_visible(),
                                      m_view->end_visible(),
                                      page_size(layout_name));

  // Make sure we properly fill out the last lines so it looks like
  // there are more torrents, yet don't hide it if we got the last one
  // in focus.
  if (range.second != m_view->end_visible())
    ++range.second;

  int   pos = 1;
  std::string buffer(m_canvas->width() + 1, ' ');
  char* last = buffer.data() + m_canvas->width() - 2 + 1;

  // Add a proper 'column info' method.
  if (layout_name == "compact") {
    print_download_column_compact(buffer.data(), last);

    m_canvas->set_default_attributes(A_BOLD);
    m_canvas->print(0, pos++, "  %s", buffer.data());
  }

  if (layout_name == "full") {
    while (range.first != range.second) {
      bool      is_focused  = range.first == m_view->focus();
      char      focus_char  = is_focused ? '*' : ' ';
      ColorKind focus_color = is_focused ? RCOLOR_FOCUS : RCOLOR_LABEL;
      auto      attr_color  = get_attr_color(range.first);

      print_download_title(buffer.data(), last, range.first->get());
      m_canvas->print(0, pos, "%c %s", focus_char, buffer.data());
      m_canvas->set_attr(2, pos++, -1, attr_color.first, attr_color.second);

      print_download_info_full(buffer.data(), last, range.first->get());
      m_canvas->print(0, pos, "%c %s", focus_char, buffer.data());
      m_canvas->set_attr(2, pos++, -1, focus_color);

      print_download_status(buffer.data(), last, range.first->get());
      m_canvas->print(0, pos, "%c %s", focus_char, buffer.data());
      m_canvas->set_attr(2, pos++, -1, focus_color);

      range.first++;
    }

  } else {
    while (range.first != range.second) {
      char focus_char = range.first == m_view->focus() ? '*' : ' ';
      auto attr_color = get_attr_color(range.first);

      print_download_info_compact(buffer.data(), last, range.first->get());
      m_canvas->print(0, pos, "%c %s", focus_char, buffer.data());
      m_canvas->set_attr(2, pos++, -1, attr_color.first, attr_color.second);

      range.first++;
    }
  }
}

// Draws the header when 'item' is null, else the row of that download. Returns
// the canvas column after the last one drawn, or -1 if not all of them fit.
int
WindowDownloadList::render_columns(core::Download* item, bool narrow, int pos, int row_offset) {
  constexpr int name_reserved = 6;

  const auto& definitions = control->object_storage()->get_str("ui.column.render").as_map();
  auto        target      = item != nullptr ? rpc::make_target(item) : rpc::make_target();

  ColumnState state;

  if (item != nullptr) {
    auto size_chunks = item->file_list()->size_chunks();

    state.done        = item->is_done() || item->data()->is_partially_done();
    state.open        = item->is_open();
    state.active      = item->is_active();
    state.downloading = item->info()->down_rate()->rate() != 0;
    state.uploading   = item->info()->up_rate()->rate() != 0;
    state.priority    = item->priority();
    state.ratio       = rpc::call_command_value("d.ratio", target);
    state.progress    = size_chunks != 0 ? uint64_t{item->file_list()->completed_chunks()} * 1000 / size_chunks : 0;
    state.unsafe_data = std::atoi(rpc::convert_to_string(rpc::call_command("d.custom", std::string("unsafe_data"), target)).c_str());
    state.throttle    = rpc::convert_to_string(rpc::call_command("d.throttle_name", torrent::Object(), target));
    state.message     = item->message();
  }

  int column = 2;

  for (const auto& [key, command] : definitions) {
    ColumnKey spec;

    if (!parse_column_key(key, &spec) || hidden_columns().count(spec.index) != 0 || (narrow && spec.sacrificial))
      continue;

    if (column + spec.width > static_cast<int>(m_canvas->width()) - name_reserved)
      return narrow || item != nullptr ? column : -1;

    std::string text  = spec.title;
    std::string color = spec.color;

    if (item != nullptr) {
      try {
        // The command may replace the color of its cell.
        canvas_color() = spec.color;
        text  = rpc::convert_to_string(rpc::call_object(command, target));
        color = canvas_color();
      } catch (torrent::input_error& e) {
        text  = e.what();
        color = "C" + std::to_string(RCOLOR_ALARM) + "/" + std::to_string(spec.width);
      } catch (torrent::bencode_error& e) {
        text  = e.what();
        color = "C" + std::to_string(RCOLOR_ALARM) + "/" + std::to_string(spec.width);
      }
    }

    m_canvas->print(column, pos, "%s", truncate_columns(text, spec.width).c_str());

    if (item != nullptr) {
      int attr_column = column;

      for (const auto& [kind, length] : parse_column_colors(color, state)) {
        int drawn = std::min(length, column + spec.width - attr_column);

        if (drawn <= 0)
          break;

        m_canvas->set_attr(attr_column, pos, drawn, m_canvas->attr_map().at(kind + row_offset), kind + row_offset);
        attr_column += drawn;
      }
    }

    column += spec.width + 1;
  }

  return column;
}

void
WindowDownloadList::redraw_columns() {
  const int width  = m_canvas->width();
  const int height = m_canvas->height();

  if (height < 5)
    return;

  // Header, dropping the sacrificial columns when the terminal is too narrow.
  bool narrow     = false;
  int  name_start = render_columns(nullptr, narrow, 1, 0);

  if (name_start < 0) {
    narrow = true;
    m_canvas->print(0, 1, "%s", std::string(width, ' ').c_str());
    name_start = render_columns(nullptr, narrow, 1, 0);
  }

  m_canvas->print(name_start, 1, "%s", truncate_columns("Name", width - name_start).c_str());

  if (width - 8 > name_start + 6)
    m_canvas->print(width - 8, 1, "Tracker");

  m_canvas->set_attr(0, 1, -1, RCOLOR_LABEL);

  auto range = advance_bidirectional(m_view->begin_visible(),
                                     m_view->focus() != m_view->end_visible() ? m_view->focus() : m_view->begin_visible(),
                                     m_view->end_visible(),
                                     page_size("columns"));

  auto find_term = rpc::call_command_string("ui.find.term");

  for (int pos = 2; range.first != range.second; pos++, range.first++) {
    core::Download* item       = range.first->get();
    bool            is_focused = range.first == m_view->focus();
    int             row_offset = (((range.first - m_view->begin_visible()) & 1) + 1) * RCOLOR_MAX;

    m_canvas->print(0, pos, is_focused ? "> " : "  ");
    m_canvas->set_attr(1, pos, -1, m_canvas->attr_map().at(RCOLOR_INFO + row_offset), RCOLOR_INFO + row_offset);

    render_columns(item, narrow, pos, row_offset);

    std::string label     = rpc::call_command_string("d.tracker_alias", rpc::make_target(item));
    int         available = width - name_start;

    // The tracker goes right aligned, leaving at least some room for the name.
    label = truncate_columns(label, std::min(20, available - 9));

    int label_width = label.empty() ? 0 : label.size() + 2;
    auto name       = truncate_columns(item->info()->name().str(), available - label_width - 1);

    auto attr_color = get_attr_color(range.first);

    m_canvas->print(name_start, pos, "%s", name.c_str());
    m_canvas->set_attr(name_start, pos, -1, attr_color.first, attr_color.second);

    // shortcut: ASCII case folding and byte offsets, wide characters before the
    // match shift the highlight.
    if (!find_term.empty()) {
      auto match = std::search(name.begin(), name.end(), find_term.begin(), find_term.end(), [](unsigned char a, unsigned char b) {
          return std::tolower(a) == std::tolower(b);
        });

      if (match != name.end())
        m_canvas->set_attr(name_start + (match - name.begin()), pos, find_term.size(), attr_color.first ^ A_REVERSE, attr_color.second);
    }

    if (label_width != 0) {
      m_canvas->print(width - label_width, pos, "{%s}", label.c_str());
      m_canvas->set_attr(width - label_width, pos, label_width, m_canvas->attr_map().at(RCOLOR_INFO + row_offset), RCOLOR_INFO + row_offset);
    }

    if (is_focused)
      m_canvas->set_attr(0, pos, 1, RCOLOR_FOCUS);
  }

  int info_pos = height - 2;

  // The graphs take the bottom lines, when the terminal has room for them.
  if (const auto& history = network_history(); history.depth() != 0 && height >= 7) {
    m_canvas->print(0, height - 2, "%s", truncate_columns(history.up_line(), width).c_str());
    m_canvas->set_attr(0, height - 2, -1, RCOLOR_SEEDING);
    m_canvas->print(0, height - 1, "%s", truncate_columns(history.down_line(), width).c_str());
    m_canvas->set_attr(0, height - 1, -1, RCOLOR_LEECHING);
    info_pos -= 2;
  }

  if (m_view->focus() == m_view->end_visible())
    return;

  std::string buffer(width + 1, ' ');
  char*       last = buffer.data() + width - 2;

  print_download_info_full(buffer.data(), last, m_view->focus()->get());
  m_canvas->print(2, info_pos, "%s", buffer.data());
  m_canvas->set_attr(0, info_pos, -1, RCOLOR_LABEL);

  print_download_status(buffer.data(), last, m_view->focus()->get());
  m_canvas->print(2, info_pos + 1, "%s", buffer.data());
  m_canvas->set_attr(0, info_pos + 1, -1, RCOLOR_LABEL);
}

} // namespace display
