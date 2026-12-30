// Copyright 2026 Summon Software Labs
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Store roots outside ASCII and on a share.

#include <filesystem>

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(paths, a_root_is_utf_8) {
  World world;
  // "Kuehlung" with its umlaut, and the word for a cabinet in Japanese, which no Western code page spells.
  const std::string folder = "K\xC3\xBChlung \xE6\xA3\x9A";
  world.options.root = world.scratch.file(folder);
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  TZM_REQUIRE(world.reopen() == ErrorCode::Ok);
  TZM_CHECK_EQ(world.engine().configuration().zone_count(), std::size_t{1});
  // The folder has the name the caller wrote, and there is only this one.
  TZM_CHECK(world.scratch.names() == std::vector<std::string>{folder});
  // Text that is not UTF-8 names nothing.
  TZM_CHECK_ERR(canonical_store_root(world.scratch.file("") + "K\xFChlung"),
                ErrorCode::StorePathInvalid);
}

#if defined(_WIN32)
TZM_TEST(paths, a_root_on_a_share_stays_on_the_share) {
  World world;
  const std::string local = world.scratch.file("shared");
  const std::string share = "\\\\localhost\\" + local.substr(0, 1) + "$" + local.substr(2);
  std::error_code code;
  std::filesystem::create_directories(tzm_test::from_utf8(local));
  if (!std::filesystem::exists(tzm_test::from_utf8(share), code)) {
    ::tzm_test::report_note("this account cannot reach its own drive through a share");
    return;
  }
  world.options.root = share;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  TZM_CHECK(std::filesystem::exists(tzm_test::from_utf8(local + "\\thermal-zones.tzm")));
  world.owned.reset();
  world.options.root = local;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  TZM_CHECK_EQ(world.engine().configuration().zone_count(), std::size_t{1});
}
#endif
