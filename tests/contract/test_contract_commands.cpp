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

// Retries of commands.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(commands, the_oldest_receipt_leaves_first) {
  World world;
  world.options.root.clear();  // four thousand commits need no disk
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  const auto advance = [&world](std::uint64_t command) {
    EpochRequest request;
    request.command = CommandId::from_value(command);
    request.attempt = AttemptId::first();
    request.expected_current = world.engine().fencing().epoch;
    request.target = request.expected_current.next();
    TZM_REQUIRE_OK(world.engine().advance_epoch(request));
    return request;
  };
  const EpochRequest oldest = advance(900000);
  for (std::uint64_t index = 0; index < kMaxRetainedReceipts - 1; ++index) {
    advance(500000 + index);
  }
  // The newest command happens to have the lowest number.
  const EpochRequest newest = advance(7);
  const auto retried = world.engine().advance_epoch(newest);
  TZM_REQUIRE_OK(retried);
  TZM_CHECK(retried.value().replayed);
  // The oldest one has the highest number, and it is the one that left.
  TZM_CHECK_ERR(world.engine().advance_epoch(oldest), ErrorCode::EpochMismatch);
}

TZM_TEST(commands, a_generation_the_engine_assigns_is_no_content) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  const auto request = world.declaration({World::zone(1)});
  const auto applied = world.engine().apply_configuration(request);
  TZM_REQUIRE_OK(applied);
  // The caller rebuilds its request from the configuration it reads now.
  auto rebuilt = request;
  rebuilt.zones = world.engine().configuration().zones();
  rebuilt.policy = world.engine().configuration().policy();
  const auto retried = world.engine().apply_configuration(rebuilt);
  TZM_REQUIRE_OK(retried);
  TZM_CHECK(retried.value().replayed);
  TZM_CHECK_EQ(retried.value().revision.raw(), applied.value().revision.raw());
  // Another declaration is still a conflict.
  rebuilt.zones[0].derate_steps = 5;
  TZM_CHECK_ERR(world.engine().apply_configuration(rebuilt), ErrorCode::IdempotencyConflict);
}
