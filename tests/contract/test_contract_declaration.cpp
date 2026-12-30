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

// Declaring the world: names, generations and the derating it carries over.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(declaration, a_name_belongs_to_one_zone_wherever_it_stands) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  auto zones = std::vector<ZoneConfiguration>{World::zone(1), World::zone(2), World::zone(3)};
  zones[2].name = zones[0].name;
  TZM_CHECK_ERR(world.engine().apply_configuration(world.declaration(zones)),
                ErrorCode::DuplicateZoneName);
}

TZM_TEST(declaration, a_zone_that_returns_is_a_new_definition) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1), World::zone(2)});
  const Configuration first = world.engine().configuration();
  const ZoneGeneration before = first.find(ZoneId::from_value(2))->generation;
  world.declare({World::zone(1)});
  auto changed = World::zone(2);
  changed.envelope.ceiling_temp = MilliCelsius{70000};
  world.declare({World::zone(1), changed});
  const Configuration last = world.engine().configuration();
  TZM_CHECK(before < last.find(ZoneId::from_value(2))->generation);
  // One that stayed as it was keeps its generation.
  TZM_CHECK(last.find(ZoneId::from_value(1))->generation ==
            first.find(ZoneId::from_value(1))->generation);
}

TZM_TEST(declaration, a_finer_ladder_does_not_lower_the_derating) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 79999);
  world.evaluate_and_publish();
  TZM_REQUIRE_EQ(world.level(1), 8U);
  auto finer = World::zone(1);
  finer.derate_steps = 64;
  world.declare({finer});
  // Full derating stays full derating until the zone is seen to be cooler.
  TZM_CHECK_EQ(world.level(1), 64U);
  TZM_CHECK_EQ(world.evaluate().find(ZoneId::from_value(1))->derate_fraction.value, kPpmScale);
  auto coarser = World::zone(1);
  coarser.derate_steps = 3;
  world.declare({coarser});
  TZM_CHECK_EQ(world.level(1), 3U);
}
