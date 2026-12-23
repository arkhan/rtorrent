#include "config.h"

#include "display/network_history.h"

#include <algorithm>
#include <torrent/exceptions.h>

#include "command_helpers.h"

namespace display {

void
NetworkHistory::set_depth(int64_t depth) {
  if (depth < 0 || depth > max_depth)
    throw torrent::input_error("network.history.depth: must be between 0 and " + std::to_string(max_depth) + ".");

  m_up.assign(depth, 0);
  m_down.assign(depth, 0);
  m_count = 0;
  m_up_line.clear();
  m_down_line.clear();
}

void
NetworkHistory::sample(uint32_t up, uint32_t down, bool auto_scale) {
  if (m_up.empty())
    return;

  m_up[m_count % m_up.size()]     = up;
  m_down[m_count % m_down.size()] = down;
  m_count++;

  refresh(auto_scale);
}

void
NetworkHistory::refresh(bool auto_scale) {
  if (m_count == 0)
    return;

  m_up_line   = format('U', m_up, auto_scale);
  m_down_line = format('D', m_down, auto_scale);
}

// "U ⌈max⌉⌊min⌋↨ " followed by the bars, newest first.
std::string
NetworkHistory::format(char kind, const std::vector<uint32_t>& data, bool auto_scale) const {
  uint64_t samples = std::min<uint64_t>(m_count, data.size());

  auto [min_itr, max_itr] = std::minmax_element(data.begin(), data.begin() + samples);
  uint32_t min_rate = *min_itr;
  uint32_t max_rate = *max_itr;

  std::string result = std::string(1, kind) + " ⌈" + format_human_size(max_rate, 0) + "⌉⌊" + format_human_size(min_rate, 0) + "⌋" +
                       (auto_scale ? "↨ " : "  ");

  // Rates this low are only noise.
  if (max_rate > 102) {
    static constexpr const char* meter[] = {"⠀", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};

    uint64_t base = auto_scale ? min_rate : 0;

    for (uint64_t i = 1; i <= samples; i++) {
      uint64_t value = data[(m_count - i) % data.size()];

      result += max_rate > base ? meter[std::min<uint64_t>(8, (value - base) * 9 / (max_rate - base))] : " ";
    }
  }

  return result;
}

NetworkHistory&
network_history() {
  static NetworkHistory history;
  return history;
}

}
