#include "test/helpers/test_fixture.h"

class TestColumnLayout : public test_fixture {
  CPPUNIT_TEST_SUITE(TestColumnLayout);

  CPPUNIT_TEST(test_keys);
  CPPUNIT_TEST(test_colors);
  CPPUNIT_TEST(test_truncate);
  CPPUNIT_TEST(test_key_definitions);

  CPPUNIT_TEST_SUITE_END();

public:
  void test_keys();
  void test_colors();
  void test_truncate();
  void test_key_definitions();
};
