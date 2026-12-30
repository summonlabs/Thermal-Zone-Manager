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

// What releases a derating step.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(derating, one_observation_counts_once) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 79999);
  world.evaluate_and_publish();
  TZM_REQUIRE_EQ(world.level(1), 8U);
  // One cool reading, evaluated and published again and again.
  world.observe(1, 50000);
  for (int round = 0; round < 12; ++round) {
    world.evaluate_and_publish();
  }
  TZM_CHECK_EQ(world.level(1), 8U);
  // Two more readings complete the hold of three and release one step.
  world.observe(1, 50000);
  world.evaluate_and_publish();
  TZM_CHECK_EQ(world.level(1), 8U);
  world.observe(1, 50000);
  const EvaluationResult third = world.evaluate_and_publish();
  TZM_CHECK(third.find(ZoneId::from_value(1))->derating_released);
  TZM_CHECK_EQ(world.level(1), 7U);
  // A warmer reading still raises the level at once.
  world.observe(1, 79999);
  world.evaluate_and_publish();
  TZM_CHECK_EQ(world.level(1), 8U);
}
