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

#ifndef THERMAL_ZONE_MANAGER_SRC_VALIDATION_HPP
#define THERMAL_ZONE_MANAGER_SRC_VALIDATION_HPP

#include <vector>

#include "thermal_zone_manager/coupling.hpp"
#include "thermal_zone_manager/errors.hpp"
#include "thermal_zone_manager/evidence.hpp"
#include "thermal_zone_manager/policy.hpp"
#include "thermal_zone_manager/zone.hpp"

// Validation is split into the phases of the public precedence table so that a
// composite request is checked in the documented order no matter which part of
// it is malformed. A caller that violates rules in two phases always sees the
// code of the earlier phase.

namespace thermal_zone_manager {
namespace detail {

// Phase 2: structural validity. The declaration alone: a zone that is still to
// be given its generation by the engine is judged by this one.
Status validate_zone_declaration(const ZoneConfiguration& zone);

// Phase 2: the same for a zone that must already carry its generation.
Status validate_zone_structural(const ZoneConfiguration& zone);

// Phase 5: numeric domain of one zone.
Status validate_zone_numeric(const ZoneConfiguration& zone);

// Phase 6: identity of one zone, ignoring duplicates.
Status validate_zone_identity(const ZoneConfiguration& zone);

// Phase 5: numeric domain of the coupling: the range of every coefficient and
// the outgoing and incoming budgets.
Status validate_coupling_numeric(const std::vector<CouplingEdge>& edges);

// Phase 6: identity of a whole declaration, duplicates included.
Status validate_identities(const std::vector<ZoneConfiguration>& zones);

// The phases of one observation, in their documented order.
Status validate_observation_structural(const TemperatureObservation& observation);  // 2
Status validate_observation_epoch(const TemperatureObservation& observation);       // 3
Status validate_observation_numeric(const TemperatureObservation& observation);     // 5
Status validate_observation_identity(const TemperatureObservation& observation);    // 6
Status validate_observation_sequence(const TemperatureObservation& observation);    // 8

}  // namespace detail
}  // namespace thermal_zone_manager

#endif  // THERMAL_ZONE_MANAGER_SRC_VALIDATION_HPP
