#include "config.h"

#include "test/src/test_command_groups.h"

#include <torrent/torrent.h>
#include <torrent/download/download.h>
#include <torrent/download/resource_manager.h>
#include <torrent/runtime/download_manager.h>

#include "control.h"
#include "core/download.h"
#include "globals.h"
#include "rpc/parse_commands.h"

CPPUNIT_TEST_SUITE_REGISTRATION(TestCommandGroups);

void initialize_command_groups();
int64_t            cg_d_group(core::Download* download);
const std::string& cg_d_group_name(core::Download* download);
void               cg_d_group_set(core::Download* download, const torrent::Object& arg);

static void
call_set(const char* value) {
  torrent::Object::list_type args;
  args.push_back(torrent::Object(int64_t{0}));
  args.push_back(torrent::Object(std::string(value)));

  rpc::commands.call_command("choke_group.up.max.set", torrent::Object::create_list_range(args.begin(), args.end()));
}

static int64_t
call_get(const char* key) {
  return rpc::commands.call_command(key, torrent::Object(int64_t{0})).as_value();
}

void
TestCommandGroups::setUp() {
  // DownloadManager::add_new() opens a socket through the mocked fd functions.
  mock_redirect_defaults();

  torrent::initialize_main_thread();
  torrent::initialize();

  if (control == nullptr)
    control = new Control;

  if (!rpc::commands.has("choke_group.up.max.set"))
    initialize_command_groups();
}

void
TestCommandGroups::tearDown() {
  torrent::cleanup();
}

void
TestCommandGroups::test_max_unchoked_in_range() {
  call_set("50");
  CPPUNIT_ASSERT_EQUAL(int64_t{50}, call_get("choke_group.up.max"));
  CPPUNIT_ASSERT_EQUAL(int64_t{0}, call_get("choke_group.up.max.unlimited"));

  call_set("-1");
  CPPUNIT_ASSERT_EQUAL(int64_t{1}, call_get("choke_group.up.max.unlimited"));
}

void
TestCommandGroups::test_download_groups() {
  auto add = [](char name) {
    torrent::Object info = torrent::Object::create_map();
    info.insert_key("name", std::string(1, name));
    info.insert_key("length", int64_t{16});
    info.insert_key("piece length", int64_t{262144});
    info.insert_key("pieces", std::string(20, char(0)));

    auto* object = new torrent::Object(torrent::Object::create_map());
    object->insert_key("info", info);
    object->insert_key("rtorrent", torrent::Object::create_map());

    return std::make_unique<core::Download>(torrent::runtime::download_manager()->add_new(std::unique_ptr<torrent::Object>(object), 0));
  };
  auto call = [](const char* key, const torrent::Object& arg) { return rpc::commands.call_command(key, arg); };
  auto tick = [] { torrent::resource_manager()->receive_tick(); };

  auto first  = add('a');
  auto second = add('b');

  CPPUNIT_ASSERT_EQUAL(int64_t{1}, call("choke_group.size", torrent::Object()).as_value());
  call("choke_group.insert", std::string("fast"));
  call("choke_group.insert", std::string("slow"));
  CPPUNIT_ASSERT_THROW(call("choke_group.insert", std::string("fast")), torrent::input_error);
  CPPUNIT_ASSERT_THROW(call("choke_group.insert", std::string("2")), torrent::input_error);
  CPPUNIT_ASSERT_EQUAL(int64_t{2}, call("choke_group.index_of", std::string("slow")).as_value());

  // Moving in both directions keeps every group's range consistent.
  cg_d_group_set(first.get(), std::string("slow"));
  cg_d_group_set(second.get(), int64_t{-2});
  tick();
  CPPUNIT_ASSERT_EQUAL(std::string("slow"), cg_d_group_name(first.get()));
  CPPUNIT_ASSERT_EQUAL(int64_t{1}, cg_d_group(second.get()));
  CPPUNIT_ASSERT_EQUAL(int64_t{1}, call("choke_group.general.size", std::string("fast")).as_value());
  CPPUNIT_ASSERT_EQUAL(int64_t{0}, call("choke_group.general.size", std::string("default")).as_value());

  cg_d_group_set(first.get(), std::string("0"));
  tick();
  CPPUNIT_ASSERT_EQUAL(int64_t{0}, cg_d_group(first.get()));

  CPPUNIT_ASSERT_THROW(cg_d_group_set(first.get(), int64_t{3}), torrent::input_error);
  CPPUNIT_ASSERT_THROW(cg_d_group_set(first.get(), int64_t{-4}), torrent::input_error);
  CPPUNIT_ASSERT_THROW(cg_d_group_set(first.get(), std::string("none")), torrent::input_error);

  // A group added after every download is gone must not break the next tick.
  for (auto* download : {first.get(), second.get()})
    torrent::runtime::download_manager()->remove(*download->download());

  call("choke_group.insert", std::string("late"));
  tick();
}

void
TestCommandGroups::test_max_unchoked_out_of_range() {
  call_set("50");

  CPPUNIT_ASSERT_THROW(call_set("4294967296"), torrent::input_error);
  CPPUNIT_ASSERT_EQUAL(int64_t{50}, call_get("choke_group.up.max"));

  CPPUNIT_ASSERT_THROW(call_set("-2"), torrent::input_error);
  CPPUNIT_ASSERT_EQUAL(int64_t{50}, call_get("choke_group.up.max"));
}
