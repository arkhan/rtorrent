#ifndef RTORRENT_DISPLAY_NETWORK_HISTORY_H
#define RTORRENT_DISPLAY_NETWORK_HISTORY_H

#include <cstdint>
#include <string>
#include <vector>

namespace display {

// The last 'depth' global up and down rates, drawn as two bar graphs by the
// 'columns' download list layout.
class NetworkHistory {
public:
  static constexpr int64_t max_depth = 10000;

  int64_t             depth() const { return m_up.size(); }
  void                set_depth(int64_t depth);

  // With 'auto_scale' the bars start at the lowest sample instead of zero.
  void                sample(uint32_t up, uint32_t down, bool auto_scale);
  void                refresh(bool auto_scale);

  const std::string&  up_line() const   { return m_up_line; }
  const std::string&  down_line() const { return m_down_line; }

private:
  std::string         format(char kind, const std::vector<uint32_t>& data, bool auto_scale) const;

  std::vector<uint32_t> m_up;
  std::vector<uint32_t> m_down;
  uint64_t              m_count{};
  std::string           m_up_line;
  std::string           m_down_line;
};

NetworkHistory& network_history();

}

#endif
