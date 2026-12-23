#include "config.h"

#include "test/src/test_command_system.h"

#include <cstdlib>
#include <fstream>
#include <unistd.h>
#include <torrent/torrent.h>
#include <torrent/runtime/socket_manager.h>
#include <torrent/utils/option_strings.h>

#include "control.h"
#include "globals.h"
#include "rpc/parse_commands.h"

CPPUNIT_TEST_SUITE_REGISTRATION(TestCommandSystem);

void initialize_command_system();
void initialize_command_dynamic();

void
TestCommandSystem::test_extensions() {
  if (!rpc::commands.has("import.return"))
    initialize_command_dynamic();

  auto parse = [](const std::string& command) {
    return rpc::parse_command_single(rpc::make_target(), command);
  };

  CPPUNIT_ASSERT_EQUAL(int64_t(1), parse("system.has=system.has").as_value());
  CPPUNIT_ASSERT_EQUAL(int64_t(1), parse("system.has=system.random=").as_value());
  CPPUNIT_ASSERT_EQUAL(int64_t(0), parse("system.has=no-such-capability").as_value());
  CPPUNIT_ASSERT(parse("system.client_version.as_value=").as_value() > 0);

  CPPUNIT_ASSERT_EQUAL(int64_t(0), parse("system.random=1").as_value());
  CPPUNIT_ASSERT_EQUAL(int64_t(7), parse("system.random=7,7").as_value());
  CPPUNIT_ASSERT_THROW(parse("system.random=0"), torrent::input_error);
  CPPUNIT_ASSERT_THROW(parse("system.random=8,7"), torrent::input_error);

  CPPUNIT_ASSERT_EQUAL(int64_t(1), parse("do={system.has=system.has}").as_value());

  char path[] = "/tmp/rtorrent_import_XXXXXX";
  int  fd     = mkstemp(path);
  CPPUNIT_ASSERT(fd >= 0);
  close(fd);

  std::ofstream(path) << "import.return=\nsystem.random=0\n";
  CPPUNIT_ASSERT(rpc::parse_command_file(path));
  unlink(path);
}

void
TestCommandSystem::setUp() {
  torrent::initialize_main_thread();
  torrent::initialize();

  if (control == nullptr)
    control = new Control;

  if (!rpc::commands.has("system.sockets.size"))
    initialize_command_system();
}

void
TestCommandSystem::tearDown() {
  torrent::cleanup();
}

void
TestCommandSystem::test_socket_category_commands() {
  for (uint32_t i = 0; i < torrent::runtime::SocketManager::category_count; ++i) {
    auto category = static_cast<torrent::runtime::socket_manager_category_t>(i);
    auto name     = "system.sockets." + torrent::option_to_str_or_throw(torrent::OPTION_SOCKET_CATEGORY, i);

    for (const auto suffix : {".size", ".max_size", ".min_alloc", ".max_alloc"})
      if (rpc::commands.has(name + suffix))
        CPPUNIT_ASSERT_NO_THROW(rpc::commands.call(name + suffix));

    const bool has_allocation = category != torrent::runtime::category_generic;

    CPPUNIT_ASSERT(rpc::commands.has(name + ".size"));
    CPPUNIT_ASSERT(rpc::commands.has(name + ".max_size"));
    CPPUNIT_ASSERT(rpc::commands.has(name + ".min_alloc"));

    CPPUNIT_ASSERT_EQUAL(has_allocation, rpc::commands.has(name + ".max_alloc"));
    CPPUNIT_ASSERT_EQUAL(has_allocation, rpc::commands.has(name + ".min_alloc.set"));
    CPPUNIT_ASSERT_EQUAL(has_allocation, rpc::commands.has(name + ".max_alloc.set"));
  }
}
