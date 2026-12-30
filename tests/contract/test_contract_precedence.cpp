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

// A request that is wrong in two phases is told the earlier one.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::EdgeSpec;
using tzm_test::World;

TZM_TEST(precedence, of_a_configuration) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  const auto refused = [&world](const ConfigurationRequest& request) {
    const auto result = world.engine().apply_configuration(request);
    return result.ok() ? ErrorCode::Ok : result.error().code();
  };
  auto request = world.declaration({World::zone(1), World::zone(2)});
  // Everything is wrong at once. Each repair reveals the next phase.
  request.zones[1].id = request.zones[0].id;
  request.zones[0].thermal_resistance = MicroKelvinPerWatt{0};
  request.coupling = tzm_test::make_edges({EdgeSpec{1, 1, 600000}, EdgeSpec{1, 9, 600000}});
  request.expected_generation = ConfigurationGeneration::from_value(5);
  request.epoch = ControlPlaneEpoch::from_value(9);
  const auto zones = request.zones;
  request.zones.clear();
  TZM_CHECK(refused(request) == ErrorCode::EmptyConfiguration);
  request.zones = zones;
  TZM_CHECK(refused(request) == ErrorCode::EpochMismatch);
  request.epoch = world.engine().fencing().epoch;
  TZM_CHECK(refused(request) == ErrorCode::FutureConfigurationGeneration);
  request.expected_generation = ConfigurationGeneration::zero();
  TZM_CHECK(refused(request) == ErrorCode::InvalidThermalResistance);
  request.zones[0].thermal_resistance = MicroKelvinPerWatt{12000};
  TZM_CHECK(refused(request) == ErrorCode::CouplingBudgetExceeded);
  request.coupling[1].coefficient = PartsPerMillion{1};
  TZM_CHECK(refused(request) == ErrorCode::DuplicateZoneId);
  request.zones[1].id = ZoneId::from_value(2);
  TZM_CHECK(refused(request) == ErrorCode::SelfCoupling);
  request.coupling[0].sink = ZoneId::from_value(2);
  TZM_CHECK(refused(request) == ErrorCode::UnknownCouplingEndpoint);
}

TZM_TEST(precedence, of_an_observation) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 50000);
  const auto refused = [&world](const TemperatureObservation& observation) {
    const auto result = world.engine().ingest_observation(observation);
    return result.ok() ? ErrorCode::Ok : result.error().code();
  };
  auto observation = world.observation(1, kMaxPlausibleMilliCelsius + 1);
  observation.sequence = ObservationSequence::zero();
  observation.zone_generation = ZoneGeneration::from_value(9);
  observation.publisher_epoch = ControlPlaneEpoch::from_value(9);
  observation.source = SourceId();
  TZM_CHECK(refused(observation) == ErrorCode::InvalidArgument);
  observation.source = SourceId::literal("case");
  TZM_CHECK(refused(observation) == ErrorCode::EpochMismatch);
  observation.publisher_epoch = world.engine().fencing().epoch;
  TZM_CHECK(refused(observation) == ErrorCode::FutureZoneGeneration);
  observation.zone_generation = world.observation(1, 0).zone_generation;
  TZM_CHECK(refused(observation) == ErrorCode::InvalidTemperature);
  observation.temperature = MilliCelsius{50000};
  TZM_CHECK(refused(observation) == ErrorCode::StaleSequence);
  // A zone nobody declared: the generation of the evidence is judged first.
  observation.zone = ZoneId::from_value(9);
  observation.evidence_generation = EvidenceGeneration::from_value(9);
  TZM_CHECK(refused(observation) == ErrorCode::FutureEvidenceGeneration);
  observation.evidence_generation = world.engine().fencing().evidence_generation;
  TZM_CHECK(refused(observation) == ErrorCode::UnknownZone);
}
