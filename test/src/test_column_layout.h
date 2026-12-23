#include "test/helpers/test_fixture.h"

class TestColumnLayout : public test_fixture {
  CPPUNIT_TEST_SUITE(TestColumnLayout);

  CPPUNIT_TEST(test_keys);
  CPPUNIT_TEST(test_colors);
  CPPUNIT_TEST(test_truncate);
  CPPUNIT_TEST(test_key_definitions);
  CPPUNIT_TEST(test_network_history);
  CPPUNIT_TEST(test_terminal_colors);
  CPPUNIT_TEST(test_silent_catch_and_maps);

  CPPUNIT_TEST_SUITE_END();

public:
  void test_keys();
  void test_colors();
  void test_truncate();
  void test_key_definitions();
  void test_network_history();
  void test_terminal_colors();
  void test_silent_catch_and_maps();
};
