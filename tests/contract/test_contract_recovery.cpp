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

// What a restart tells, and what the report of it keeps saying.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(recovery, the_report_keeps_telling_what_happened_at_the_open) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 50000);
  TZM_REQUIRE(world.reopen() == ErrorCode::Ok);
  const RecoveryReport before = world.engine().recovery_report();
  TZM_CHECK_EQ(before.zone_count, std::size_t{1});
  world.declare({World::zone(1), World::zone(2)});
  world.observe(1, 51000);
  world.observe(2, 51000);
  const RecoveryReport after = world.engine().recovery_report();
  TZM_CHECK_EQ(after.zone_count, before.zone_count);
  TZM_CHECK_EQ(after.observation_count, before.observation_count);
  TZM_CHECK_EQ(after.revision.raw(), before.revision.raw());
  TZM_CHECK_EQ(after.commit.raw(), before.commit.raw());
}
