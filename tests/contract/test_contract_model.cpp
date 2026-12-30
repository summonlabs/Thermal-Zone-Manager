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

// Any sequence of calls: the store opens again with the same world, a retry
// changes nothing, and derating falls only with new cool readings.

#include <map>
#include <random>

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::EdgeSpec;
using tzm_test::World;

TZM_TEST(model, any_sequence_of_calls_keeps_the_promises) {
  for (std::uint32_t seed = 1; seed <= 10; ++seed) {
    World world;
    world.options.slot_capacity = kMinStoreSlotPayload;
    TZM_REQUIRE(world.open() == ErrorCode::Ok);
    std::mt19937 random(seed);
    const auto pick = [&random](std::uint32_t count) {
      return static_cast<std::uint32_t>(random() % count);
    };
    std::map<std::uint32_t, int> cool_readings;
    const auto declare = [&]() {
      std::vector<ZoneConfiguration> zones;
      for (std::uint32_t id = 1; id <= 4; ++id) {
        if (id > 1 && pick(5) == 0) {
          continue;
        }
        auto zone = World::zone(id, pick(3) == 0 ? 0 : 1000000);
        zone.derate_steps = 4U << pick(3);
        if (pick(4) == 0) {
          zone.declared_heat.reset();
        }
        zones.push_back(zone);
      }
      std::vector<EdgeSpec> edges;
      for (std::size_t index = 1; index < zones.size(); ++index) {
        edges.push_back(EdgeSpec{static_cast<std::uint32_t>(zones[index - 1].id.raw()),
                                 static_cast<std::uint32_t>(zones[index].id.raw()), 200000});
      }
      const auto request = world.declaration(zones, edges, 1 + pick(3));
      const auto applied = world.engine().apply_configuration(request);
      TZM_REQUIRE_OK(applied);
      const auto retried = world.engine().apply_configuration(request);
      TZM_REQUIRE_OK(retried);
      TZM_CHECK_EQ(retried.value().revision.raw(), applied.value().revision.raw());
    };
    declare();
    for (int step = 0; step < 80; ++step) {
      std::map<std::uint64_t, std::int32_t> before;
      const Configuration live = world.engine().configuration();
      const auto fraction = [&world](const ZoneConfiguration& zone) {
        const DeratingState state = world.engine().derating_for(zone.id);
        return derate_fraction(state.published_level, zone.derate_steps).value;
      };
      for (const auto& zone : live.zones()) {
        before[zone.id.raw()] = fraction(zone);
      }
      switch (pick(8)) {
        case 0:
          declare();
          break;
        case 1:
          TZM_REQUIRE(world.reopen() == ErrorCode::Ok);
          TZM_CHECK(world.engine().configuration() == live);
          cool_readings.clear();
          break;
        case 2:
        case 3:
        case 4: {
          const auto id = static_cast<std::uint32_t>(
              live.zones()[pick(static_cast<std::uint32_t>(live.zone_count()))].id.raw());
          const std::int64_t temperature = pick(4) == 0 ? 79999 : 20000;
          const auto observation = world.observation(id, temperature);
          TZM_REQUIRE_OK(world.engine().ingest_observation(observation));
          TZM_REQUIRE_OK(world.engine().ingest_observation(observation));
          cool_readings[id] = temperature == 20000 ? cool_readings[id] + 1 : 0;
          break;
        }
        default:
          world.evaluate_and_publish();
          break;
      }
      const Configuration now = world.engine().configuration();
      for (const auto& zone : now.zones()) {
        const auto known = before.find(zone.id.raw());
        if (known != before.end() && fraction(zone) < known->second) {
          // The hold is three readings, whatever happened in between.
          auto& readings = cool_readings[static_cast<std::uint32_t>(zone.id.raw())];
          TZM_CHECK(readings >= 3);
          readings -= 3;
        }
      }
    }
    TZM_CHECK(world.reopen() == ErrorCode::Ok);
  }
}
