#include "config.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>
#include <torrent/rate.h>
#include <torrent/torrent.h>
#include <torrent/utils/log.h>

#include "core/download.h"
#include "core/manager.h"
#include "core/view.h"
#include "display/column_layout.h"
#include "display/network_history.h"
#include "rpc/parse.h"
#include "ui/download_list.h"
#include "ui/element_download_list.h"
#include "ui/root.h"

#include "globals.h"
#include "control.h"
#include "command_helpers.h"

namespace {

// The column definitions of 'rtorrent-ps-ch', adjusted to the current commands.
// Spec: "sort:[?]width[Ccolor/length...]:title".
constexpr const char* default_columns = R"(method.insert = ui.column.render, multi|rlookup|static
# Status flags
method.set_key = ui.column.render, "100:1C95/1:❢", ((array.at, {" ", "♺", "ʘ", "⚠", "◔", "⇕", "↯", "¿", "⨂", "⋫", "☡"}, ((d.message.alert))))
method.set_key = ui.column.render, "110:?1C92/1:☢", ((string.map, ((cat, ((d.is_open)), ((d.is_active)))), {00, "▪"}, {01, "▪"}, {10, "╍"}, {11, "▹"}))
method.set_key = ui.column.render, "120:?1:☍", ((array.at, {"⚯", " "}, ((not, ((d.tied_to_file))))))
method.set_key = ui.column.render, "130:?1:⌘", ((array.at, {"⚒", "◌"}, ((d.ignore_commands))))
# Scrape info
method.set_key = ui.column.render, "200:?2C23/2: ↺", ((convert.magnitude, ((d.tracker_scrape.downloaded))))
method.set_key = ui.column.render, "210:?2C15/2: ⤴", ((convert.magnitude, ((d.tracker_scrape.complete))))
method.set_key = ui.column.render, "220:?2C14/2: ⤵", ((convert.magnitude, ((d.tracker_scrape.incomplete))))
# Traffic indicator and connected peers
method.set_key = ui.column.render, "300:?1:↕", ((string.map, ((cat, ((not, ((d.up.rate)))), ((not, ((d.down.rate)))))), {00, "⇅"}, {01, "↟"}, {10, "↡"}, {11, " "}))
method.set_key = ui.column.render, "400:?2C28/2: ℞", ((convert.magnitude, ((d.peers_connected))))
# Upload rate or last active time, upload total
method.set_key = ui.column.render, "500:5C70/5: ∆⋮ ⟲", ((if, ((d.up.rate)), ((cat, " ", ((convert.human_size, ((d.up.rate)), ((value, 10)))))), ((if, ((d.peers_connected)), ((cat, "   0”")), ((convert.time_delta, ((d.custom.as_value, last_active))))))))
method.set_key = ui.column.render, "600:?6C23/5C21/1:  Σ⇈  ", ((if, ((d.up.total)), ((convert.human_size, ((d.up.total)), ((value, 0)))), ((cat, "   ⋅  "))))
# Download rate or completion (else loading) time
method.set_key = ui.column.render, "700:5C90/5: ∇⋮ ◷", ((if, ((d.down.rate)), ((cat, " ", ((convert.human_size, ((d.down.rate)), ((value, 10)))))), ((convert.time_delta, ((if, ((d.timestamp.finished)), ((d.timestamp.finished)), ((d.load_date))))))))
# Data size, progress and ratio
method.set_key = ui.column.render, "800:4C15/3C21/1:  ⛁ ", ((convert.human_size, ((d.selected_size_bytes))))
method.set_key = ui.column.render, "900:1C94/1:⣿", ((string.substr, " ⠁⠉⠋⠛⠟⠿⡿⣿❚✔", ((math.div, ((math.mul, ((d.completed_chunks)), ((value, 10)))), ((math.max, ((value, 1)), ((math.add, ((d.completed_chunks)), ((d.wanted_chunks)))))))), ((value, 1)), "✔"))
method.set_key = ui.column.render, "920:1C93/1:☯", ((string.substr, "☹➀➁➂➃➄➅➆➇➈➉⊛", ((math.div, ((d.ratio)), ((value, 1000)))), ((value, 1)), "⊛"))
# Priority, throttle and the 'tagged' view
method.set_key = ui.column.render, "940:1C91/1:✰", ((array.at, {"✖", "⇣", " ", "⇡"}, ((d.priority))))
method.set_key = ui.column.render, "950:1:⊘", ((if, ((string.equals, ((d.throttle_name)), NULL)), ((cat, "∞")), ((d.throttle_name))))
method.set_key = ui.column.render, "980:1C16/1:⚑", ((array.at, {" ", "⚑"}, ((d.views.has, tagged))))
)";

// Indexes of every defined column that passes 'predicate'.
template <typename Predicate>
std::vector<std::pair<display::ColumnKey, std::string>>
column_keys(Predicate predicate) {
  std::vector<std::pair<display::ColumnKey, std::string>> result;

  for (const auto& [key, command] : control->object_storage()->get_str("ui.column.render").as_map()) {
    display::ColumnKey column;

    if (display::parse_column_key(key, &column) && predicate(column))
      result.emplace_back(column, key);
  }

  return result;
}

torrent::Object
apply_column_visibility(const torrent::Object::list_type& args, bool hide) {
  for (const auto& arg : args) {
    int index = rpc::convert_to_value(arg);

    if (hide)
      display::hidden_columns().insert(index);
    else
      display::hidden_columns().erase(index);
  }

  return torrent::Object();
}

torrent::Object
apply_column_is_hidden(const torrent::Object::list_type& args) {
  if (args.size() != 1)
    throw torrent::input_error("ui.column.is_hidden: takes one column index.");

  return static_cast<int64_t>(display::hidden_columns().count(rpc::convert_to_value(args.front())));
}

torrent::Object
retrieve_column_spec(const torrent::Object::list_type& args) {
  if (args.size() != 1)
    throw torrent::input_error("ui.column.spec: takes one column index.");

  auto index = rpc::convert_to_value(args.front());
  auto found = column_keys([index](const auto& column) { return column.index == index; });

  return found.empty() ? std::string() : found.back().second;
}

torrent::Object
retrieve_hidden_columns() {
  auto result = torrent::Object::create_list();

  for (int index : display::hidden_columns())
    result.as_list().push_back(static_cast<int64_t>(index));

  return result;
}

torrent::Object
retrieve_sacrificial_columns() {
  auto result = torrent::Object::create_list();

  for (const auto& entry : column_keys([](const auto& column) { return column.sacrificial; }))
    result.as_list().push_back(static_cast<int64_t>(entry.first.index));

  return result;
}

torrent::Object
apply_sacrificed_toggle() {
  bool hide = !rpc::call_command_value("ui.column.sacrificed");

  rpc::call_command_set_value("ui.column.sacrificed.set", hide);

  return apply_column_visibility(retrieve_sacrificial_columns().as_list(), hide);
}

std::string
lowercase(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
  return text;
}

// Moves the focus to the next download whose name contains 'ui.find.term',
// ignoring ASCII case and wrapping around.
torrent::Object
apply_find_next() {
  auto term = lowercase(rpc::call_command_string("ui.find.term"));
  auto list = control->ui() != nullptr ? control->ui()->download_list() : nullptr;

  if (term.empty() || list == nullptr)
    return torrent::Object();

  core::View* view = list->current_view();

  if (view->empty_visible())
    return torrent::Object();

  auto current = view->focus() == view->end_visible() ? view->end_visible() - 1 : view->focus();
  auto itr     = current;

  do {
    if (++itr == view->end_visible())
      itr = view->begin_visible();

    if (lowercase((*itr)->info()->name().str()).find(term) != std::string::npos) {
      view->set_focus(itr);
      view->set_last_changed();
      return torrent::Object();
    }
  } while (itr != current);

  control->core()->push_log_std("Cannot find anything matching '" + term + "'.");
  return torrent::Object();
}

std::string
ui_current_view_name() {
  auto list = control->ui() != nullptr ? control->ui()->download_list() : nullptr;

  return list != nullptr ? list->current_view()->name() : std::string();
}

torrent::Object
apply_view_collapsed_toggle(const std::string& name) {
  auto view = name.empty() ? ui_current_view_name() : name;

  if (view.empty())
    throw torrent::input_error("view.collapsed.toggle: no view name given.");

  auto& views = display::collapsed_views();

  if (views.erase(view) != 0)
    return int64_t(0);

  views.insert(view);
  return int64_t(1);
}

torrent::Object
apply_focus(void (ui::ElementDownloadList::*move)()) {
  auto list = control->ui() != nullptr ? control->ui()->download_list() : nullptr;

  if (list != nullptr && !list->current_view()->empty_visible())
    (list->element_download_list()->*move)();

  return torrent::Object();
}

torrent::Object
apply_bind_key(const torrent::Object::list_type& args) {
  if (args.size() != 3)
    throw torrent::input_error("ui.bind_key: takes a display, a key and commands.");

  auto itr      = args.begin();
  auto element  = rpc::convert_to_string(*itr++);
  auto key_name = rpc::convert_to_string(*itr++);
  auto commands = rpc::convert_to_string(*itr);

  if (element != "download_list")
    throw torrent::input_error("ui.bind_key: unknown display '" + element + "'.");

  int key = parse_key_definition(key_name);

  auto& bindings = ui::ElementDownloadList::custom_bindings();

  if (bindings.count(key) != 0 && rpc::call_command_value("ui.bind_key.verbose") != 0)
    control->core()->push_log_std("Replaced key binding for " + key_name + " with " + commands.substr(0, 30));

  bindings[key] = commands;

  // The user interface does not exist yet while the config files are read.
  if (auto list = control->ui() != nullptr ? control->ui()->download_list() : nullptr; list != nullptr)
    list->element_download_list()->bind_custom_key(key);

  return torrent::Object();
}

}

bool
history_auto_scale() {
  return rpc::call_command_value("network.history.auto_scale") != 0;
}

// A single character, '^x' for control keys, or a four digit octal key code.
int
parse_key_definition(const std::string& definition) {
  if (definition.size() == 1)
    return static_cast<unsigned char>(definition[0]);

  if (definition.size() == 2 && definition[0] == '^')
    return definition[1] & 31;

  if (definition.size() == 4 && definition[0] == '0' && definition.find_first_not_of("01234567") == std::string::npos)
    return std::strtol(definition.c_str(), nullptr, 8);

  throw torrent::input_error("Bad key definition '" + definition + "'.");
}

void
initialize_command_column() {
  CMD2_ANY        ("network.history.depth",      [](auto, auto) { return display::network_history().depth(); });
  CMD2_ANY_VALUE_V("network.history.depth.set",  [](auto, auto& value) { display::network_history().set_depth(value); });
  CMD2_ANY_V      ("network.history.refresh",    [](auto, auto) { display::network_history().refresh(history_auto_scale()); });
  CMD2_ANY_V      ("network.history.sample",     [](auto, auto) {
      display::network_history().sample(torrent::up_rate()->rate(), torrent::down_rate()->rate(), history_auto_scale());
    });
  CMD2_VAR_BOOL   ("network.history.auto_scale", 1);
  CMD2_ANY_LIST   ("ui.column.hide",             [](auto, const auto& args) { return apply_column_visibility(args, true); });
  CMD2_ANY_LIST   ("ui.column.show",             [](auto, const auto& args) { return apply_column_visibility(args, false); });
  CMD2_ANY_LIST   ("ui.column.is_hidden",        [](auto, const auto& args) { return apply_column_is_hidden(args); });
  CMD2_ANY_LIST   ("ui.column.spec",             [](auto, const auto& args) { return retrieve_column_spec(args); });
  CMD2_ANY        ("ui.column.hidden.list",      [](auto, auto) { return retrieve_hidden_columns(); });
  CMD2_ANY        ("ui.column.sacrificial.list", [](auto, auto) { return retrieve_sacrificial_columns(); });
  CMD2_VAR_VALUE  ("ui.column.sacrificed", 0);
  CMD2_ANY        ("ui.column.sacrificed.toggle", [](auto, auto) { return apply_sacrificed_toggle(); });

  CMD2_VAR_STRING ("ui.find.term", "");
  CMD2_ANY        ("ui.find.next",               [](auto, auto) { return apply_find_next(); });

  CMD2_ANY_LIST   ("ui.bind_key",                [](auto, const auto& args) { return apply_bind_key(args); });
  CMD2_VAR_VALUE  ("ui.bind_key.verbose", 1);

  CMD2_ANY_STRING ("view.collapsed.toggle",      [](auto, const auto& name) { return apply_view_collapsed_toggle(name); });
  CMD2_ANY        ("ui.canvas_color",            [](auto, auto) { return display::canvas_color(); });
  CMD2_ANY_STRING ("ui.canvas_color.set",        [](auto, const auto& color) { display::canvas_color() = color; return torrent::Object(); });

  CMD2_ANY        ("ui.focus.home",              [](auto, auto) { return apply_focus(&ui::ElementDownloadList::receive_home); });
  CMD2_ANY        ("ui.focus.end",               [](auto, auto) { return apply_focus(&ui::ElementDownloadList::receive_end); });
  CMD2_ANY        ("ui.focus.pgup",              [](auto, auto) { return apply_focus(&ui::ElementDownloadList::receive_pageprev); });
  CMD2_ANY        ("ui.focus.pgdn",              [](auto, auto) { return apply_focus(&ui::ElementDownloadList::receive_pagenext); });

  CMD2_ANY        ("system.colors.max",          [](auto, auto) { return int64_t(terminal_colors()); });
  CMD2_ANY        ("system.colors.enabled",      [](auto, auto) { return int64_t(terminal_colors() > 0); });
  CMD2_ANY        ("system.colors.rgb",          [](auto, auto) { return int64_t(terminal_can_change_color()); });

  // Names used by rtorrent-ps-ch configurations.
  CMD2_REDIRECT   ("string.len",        "string.length");
  CMD2_REDIRECT   ("string.startswith", "string.starts_with");
  CMD2_REDIRECT   ("string.endswith",   "string.ends_with");
  CMD2_REDIRECT   ("tied.start",        "start_tied");
  CMD2_REDIRECT   ("untied.stop",       "stop_untied");
  CMD2_REDIRECT   ("untied.close",      "close_untied");
  CMD2_REDIRECT   ("untied.remove",     "remove_untied");

  rpc::parse_command_multiple(rpc::make_target(), default_columns, default_columns + std::strlen(default_columns));

  // Defaults the user can rebind.
  ui::ElementDownloadList::custom_bindings()['*']  = "view.collapsed.toggle=";
  ui::ElementDownloadList::custom_bindings()['/']  = "ui.column.sacrificed.toggle=";
  ui::ElementDownloadList::custom_bindings()[0413] = "ui.find.next="; // F3
}
