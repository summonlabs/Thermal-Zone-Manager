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

// The budget of an opener that waits for the writer lock.

#include <chrono>

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(lock, a_wait_ends_with_its_budget) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  EngineOptions second = world.options;
  second.lock_wait = Nanoseconds{50000000};
  const auto begin = std::chrono::steady_clock::now();
  TZM_CHECK_ERR(ThermalZoneEngine::open(second), ErrorCode::StoreLocked);
  TZM_CHECK(std::chrono::steady_clock::now() - begin >= std::chrono::milliseconds(50));
  TZM_CHECK(world.engine().holds_writer());
}
