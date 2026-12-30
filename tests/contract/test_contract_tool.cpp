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

// The command line tool.

#include "contract/run_program.hpp"
#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(tool, a_store_folder_may_have_any_name) {
  const tzm_test::Scratch scratch;
  const std::string store = scratch.file("Halle \xC3\x9C \xE6\xA3\x9A");
  const auto scenario =
      tzm_test::Program(scratch, PROGRAM_TZM, {"scenario", "--store", store}, scratch.file(""))
          .finish();
  TZM_CHECK_EQ(scenario.code, 0);
  TZM_CHECK_EQ(scenario.err, std::string());
  const auto inspected =
      tzm_test::Program(scratch, PROGRAM_TZM, {"inspect", "--store", store}, scratch.file(""))
          .finish();
  TZM_CHECK_EQ(inspected.code, 0);
  TZM_CHECK(inspected.out.find("rack-4") != std::string::npos);
  // The library finds the same store under the same name.
  World world;
  world.options.root = store;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  TZM_CHECK_EQ(world.engine().configuration().zone_count(), std::size_t{4});
}
