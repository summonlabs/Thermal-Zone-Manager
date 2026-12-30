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

// Heat that reaches a zone through another one.

#include <algorithm>

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::EdgeSpec;
using tzm_test::World;

TZM_TEST(coupling, unknown_heat_is_carried_through_a_zone_without_heat) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  // 1 -> 2 -> 3. Nobody knows the heat of zone 1, and zone 2 has none itself.
  auto unknown = World::zone(1);
  unknown.declared_heat.reset();
  world.declare({unknown, World::zone(2, 0), World::zone(3, 0)},
                {EdgeSpec{1, 2, 500000}, EdgeSpec{2, 3, 500000}}, 2);
  world.observe(3, 50000);
  const EvaluationResult result = world.evaluate();
  const ZoneThermalState* last = result.find(ZoneId::from_value(3));
  TZM_REQUIRE(last != nullptr);
  TZM_CHECK(!last->coupled_heat_known);
  TZM_CHECK(last->headroom.status == HeadroomStatus::Indeterminate);
  TZM_CHECK(!last->allowance_known);
  // The constraint says why.
  TZM_CHECK(std::count(last->reasons.begin(), last->reasons.end(),
                       ConstraintReason::NeighbourHeatUnknown) == 1);
}

TZM_TEST(coupling, one_zone_beyond_every_bound_leaves_the_others_their_answer) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  auto hot = World::zone(2);
  hot.thermal_resistance = MicroKelvinPerWatt{kMaxPlausibleResistance};
  world.declare({World::zone(1, kMaxPlausibleMilliWatts), hot, World::zone(3)},
                {EdgeSpec{1, 2, 900000}});
  for (std::uint32_t id = 1; id <= 3; ++id) {
    world.observe(id, 50000);
  }
  const auto result = world.engine().evaluate(world.question());
  TZM_REQUIRE_OK(result);
  TZM_CHECK(result.value().constraint_for(ZoneId::from_value(2))->kind ==
            PlacementConstraintKind::Prohibited);
  TZM_CHECK(result.value().find(ZoneId::from_value(2))->band == ThermalBand::Critical);
  TZM_CHECK(result.value().constraint_for(ZoneId::from_value(3))->kind ==
            PlacementConstraintKind::Bounded);
}
