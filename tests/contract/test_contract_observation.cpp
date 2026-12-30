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

// Observations: replays, and evidence that says of itself that it is old.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(observation, a_redelivery_returns_the_original_receipt) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1), World::zone(2)});
  const auto observation = world.observation(1, 50000);
  const auto original = world.engine().ingest_observation(observation);
  TZM_REQUIRE_OK(original);
  world.observe(2, 50000);
  world.observe(2, 51000);
  const auto again = world.engine().ingest_observation(observation);
  TZM_REQUIRE_OK(again);
  TZM_CHECK(again.value().replayed);
  TZM_CHECK_EQ(again.value().revision.raw(), original.value().revision.raw());
  TZM_CHECK_EQ(again.value().commit.raw(), original.value().commit.raw());
  TZM_CHECK_EQ(again.value().fingerprint, original.value().fingerprint);
}

TZM_TEST(observation, what_was_read_back_from_a_store_is_not_fresh) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  auto observation = world.observation(1, 50000);
  observation.provenance = ProvenanceKind::RecoveredStore;
  TZM_REQUIRE_OK(world.engine().ingest_observation(observation));
  TZM_CHECK(world.engine().evidence_for(ZoneId::from_value(1)).freshness ==
            EvidenceFreshness::Recovered);
  const EvaluationResult result = world.evaluate();
  TZM_CHECK(result.constraint_for(ZoneId::from_value(1))->kind ==
            PlacementConstraintKind::Indeterminate);
  world.observe(1, 50000);
  TZM_CHECK(world.engine().evidence_for(ZoneId::from_value(1)).freshness ==
            EvidenceFreshness::Fresh);
}
