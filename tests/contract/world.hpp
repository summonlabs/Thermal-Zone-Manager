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

#ifndef TZM_TEST_CONTRACT_WORLD_HPP
#define TZM_TEST_CONTRACT_WORLD_HPP

// An engine over a store of its own, with a clock the case sets, and requests
// that are right unless the case changes them.

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "contract/scratch.hpp"
#include "fixtures.hpp"
#include "test_harness.hpp"
#include "thermal_zone_manager/thermal_zone_manager.hpp"

namespace tzm_test {

struct World {
  Scratch scratch;
  ManualClock clock;
  EngineOptions options;
  std::unique_ptr<ThermalZoneEngine> owned;
  std::uint64_t command = 100;
  std::uint64_t evaluation_id = 100;

  World() {
    clock.set(Timestamp{1700000000LL * kSecondNs});
    options.root = scratch.file("store");
    options.access = StoreAccess::ReadWrite;
    options.create_if_missing = true;
    options.clock = &clock;
  }

  ThermalZoneEngine& engine() { return *owned; }

  ErrorCode open() {
    auto opened = ThermalZoneEngine::open(options);
    if (!opened.ok()) {
      return opened.error().code();
    }
    owned = std::move(opened.value());
    if (engine().fencing().epoch.is_zero()) {
      thermal_zone_manager::EpochRequest request;
      request.command = CommandId::from_value(1);
      request.attempt = AttemptId::first();
      request.target = ControlPlaneEpoch::first();
      TZM_CHECK_OK(engine().advance_epoch(request));
    }
    return ErrorCode::Ok;
  }
  ErrorCode reopen() {
    owned.reset();
    return open();
  }

  static ZoneConfiguration zone(std::uint32_t id, std::int64_t declared_heat_mw = 0) {
    ZoneSpec spec;
    spec.id = id;
    spec.name = "zone-" + std::to_string(id);
    spec.declared_heat_mw = declared_heat_mw;
    ZoneConfiguration made = make_zone(spec);
    made.generation = thermal_zone_manager::ZoneGeneration::zero();
    return made;
  }

  ConfigurationRequest declaration(std::vector<ZoneConfiguration> zones,
                                   const std::vector<EdgeSpec>& edges = {}, std::uint32_t hops = 1) {
    ConfigurationRequest request;
    request.command = CommandId::from_value(++command);
    request.attempt = AttemptId::first();
    request.epoch = engine().fencing().epoch;
    request.expected_generation = engine().configuration().generation();
    request.zones = std::move(zones);
    request.coupling = make_edges(edges);
    request.policy.coupling_hops = hops;
    request.policy.release_hold_observations = 3;
    return request;
  }
  void declare(std::vector<ZoneConfiguration> zones, const std::vector<EdgeSpec>& edges = {},
               std::uint32_t hops = 1) {
    TZM_REQUIRE_OK(engine().apply_configuration(declaration(std::move(zones), edges, hops)));
  }

  TemperatureObservation observation(std::uint32_t id, std::int64_t temperature_mc) {
    const Configuration live = engine().configuration();
    TemperatureObservation made;
    made.zone = ZoneId::from_value(id);
    const ZoneConfiguration* declared = live.find(made.zone);
    made.zone_generation = declared != nullptr ? declared->generation
                                               : thermal_zone_manager::ZoneGeneration::first();
    made.evidence_generation = live.evidence_generation();
    const ZoneEvidence held = engine().evidence_for(made.zone);
    made.sequence = held.present ? held.observation.sequence.next()
                                 : thermal_zone_manager::ObservationSequence::first();
    made.temperature = MilliCelsius{temperature_mc};
    made.source = thermal_zone_manager::SourceId::literal("case");
    made.provenance = ProvenanceKind::SyntheticHarness;
    made.observed_at = clock.now();
    made.validity = Nanoseconds{60 * kSecondNs};
    made.publisher_epoch = engine().fencing().epoch;
    made.publisher_incarnation = engine().incarnation();
    return made;
  }
  void observe(std::uint32_t id, std::int64_t temperature_mc) {
    TZM_REQUIRE_OK(engine().ingest_observation(observation(id, temperature_mc)));
  }

  EvaluationRequest question() {
    EvaluationRequest request;
    request.id = EvaluationId::from_value(++evaluation_id);
    request.epoch = engine().fencing().epoch;
    request.configuration_generation = engine().configuration().generation();
    request.evidence_generation = engine().configuration().evidence_generation();
    return request;
  }
  EvaluationResult evaluate() {
    const auto result = engine().evaluate(question());
    TZM_REQUIRE_OK(result);
    return result.value();
  }
  EvaluationCommitRequest publication(const EvaluationResult& result) {
    EvaluationCommitRequest request;
    request.command = CommandId::from_value(++command);
    request.attempt = AttemptId::first();
    request.epoch = engine().fencing().epoch;
    request.evaluation = result.id();
    request.configuration_generation = result.configuration_generation();
    request.evidence_generation = result.evidence_generation();
    request.basis_revision = result.basis_revision();
    return request;
  }
  EvaluationResult evaluate_and_publish() {
    EvaluationResult result = evaluate();
    TZM_REQUIRE_OK(engine().commit_evaluation(publication(result)));
    return result;
  }
  std::uint32_t level(std::uint32_t id) {
    return engine().derating_for(ZoneId::from_value(id)).published_level;
  }
};

}  // namespace tzm_test

#endif  // TZM_TEST_CONTRACT_WORLD_HPP
