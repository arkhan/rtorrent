#include "config.h"

#include "test/src/test_column_layout.h"

#include <clocale>

#include "command_helpers.h"
#include "display/color_map.h"
#include "display/column_layout.h"

CPPUNIT_TEST_SUITE_REGISTRATION(TestColumnLayout);

using display::color_segments;

void
TestColumnLayout::test_keys() {
  display::ColumnKey key;

  CPPUNIT_ASSERT(display::parse_column_key("600:?6C23/5C21/1:  Σ⇈  ", &key));
  CPPUNIT_ASSERT_EQUAL(600, key.index);
  CPPUNIT_ASSERT(key.sacrificial);
  CPPUNIT_ASSERT_EQUAL(6, key.width);
  CPPUNIT_ASSERT_EQUAL(std::string("C23/5C21/1"), key.color);
  CPPUNIT_ASSERT_EQUAL(std::string("  Σ⇈  "), key.title);

  CPPUNIT_ASSERT(display::parse_column_key("950:1:⊘", &key));
  CPPUNIT_ASSERT(!key.sacrificial);
  CPPUNIT_ASSERT(key.color.empty());

  for (const char* bad : {"", "abc", "10", "10:x:t", "10:1", "10:1X:t", "10:-1:t"})
    CPPUNIT_ASSERT(!display::parse_column_key(bad, &key));
}

void
TestColumnLayout::test_colors() {
  display::ColumnState state;

  CPPUNIT_ASSERT(display::parse_column_colors("C23/5C21/1", state) ==
                 (color_segments{{display::RCOLOR_COMPLETE, 5}, {display::RCOLOR_INFO, 1}}));

  // Dynamic time colors expand into several segments.
  state.uploading = true;
  CPPUNIT_ASSERT(display::parse_column_colors("C70/5", state) ==
                 (color_segments{{display::RCOLOR_SEEDING, 4}, {display::RCOLOR_COMPLETE, 1}}));

  state.ratio = 5000;
  state.priority = 3;
  CPPUNIT_ASSERT(display::parse_column_colors("C93/1C91/1", state) ==
                 (color_segments{{display::RCOLOR_PROGRESS120, 1}, {display::RCOLOR_PROGRESS120, 1}}));
  CPPUNIT_ASSERT_EQUAL(int(display::RCOLOR_PROGRESS0), display::ratio_color(-1));
  CPPUNIT_ASSERT_EQUAL(int(display::RCOLOR_PROGRESS100), display::ratio_color(1000));

  // Unknown codes show as alarm, malformed input ends the list.
  CPPUNIT_ASSERT(display::parse_column_colors("C99/2", state) == (color_segments{{display::RCOLOR_ALARM, 2}}));
  CPPUNIT_ASSERT(display::parse_column_colors("C21", state).empty());
  CPPUNIT_ASSERT(display::parse_column_colors("", state).empty());
}

void
TestColumnLayout::test_truncate() {
  std::string previous = std::setlocale(LC_CTYPE, nullptr);
  std::setlocale(LC_CTYPE, "C.UTF-8");

  CPPUNIT_ASSERT_EQUAL(std::string("ab"), display::truncate_columns("abc", 2));
  CPPUNIT_ASSERT_EQUAL(std::string("⣿✔"), display::truncate_columns("⣿✔x", 2));
  // Double width characters are not split.
  CPPUNIT_ASSERT_EQUAL(std::string("日"), display::truncate_columns("日本", 3));
  CPPUNIT_ASSERT_EQUAL(std::string(), display::truncate_columns("abc", -1));

  std::setlocale(LC_CTYPE, previous.c_str());
}

void
TestColumnLayout::test_key_definitions() {
  CPPUNIT_ASSERT_EQUAL(int('*'), parse_key_definition("*"));
  CPPUNIT_ASSERT_EQUAL(6, parse_key_definition("^F"));
  CPPUNIT_ASSERT_EQUAL(0413, parse_key_definition("0413"));
  CPPUNIT_ASSERT_THROW(parse_key_definition(""), torrent::input_error);
  CPPUNIT_ASSERT_THROW(parse_key_definition("ab"), torrent::input_error);
  CPPUNIT_ASSERT_THROW(parse_key_definition("0999"), torrent::input_error);
}
