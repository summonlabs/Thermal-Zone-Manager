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

// close() beside every other call.

#include <atomic>
#include <thread>

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(threads, closing_beside_callers_releases_nothing_they_still_use) {
  for (int round = 0; round < 40; ++round) {
    World world;
    world.options.slot_capacity = kMinStoreSlotPayload;
    TZM_REQUIRE(world.open() == ErrorCode::Ok);
    world.declare({World::zone(1)});
    const auto observation = world.observation(1, 50000);
    std::atomic<int> started{0};
    std::atomic<int> wrong{0};
    const auto call = [&]() {
      ++started;
      for (int index = 0; index < 3000; ++index) {
        const auto result = world.engine().ingest_observation(observation);
        if (!result.ok() && result.error().code() != ErrorCode::StoreClosed) {
          ++wrong;
        }
        static_cast<void>(world.engine().holds_writer());
      }
    };
    std::thread first(call);
    std::thread second(call);
    while (started.load() < 2) {
      std::this_thread::yield();
    }
    TZM_CHECK_OK(world.engine().close());
    first.join();
    second.join();
    TZM_CHECK_EQ(wrong.load(), 0);
    TZM_CHECK(!world.engine().holds_writer());
  }
}
