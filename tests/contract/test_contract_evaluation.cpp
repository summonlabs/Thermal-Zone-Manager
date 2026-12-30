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

// Publishing an evaluation.

#include "world.hpp"

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(evaluation, a_stale_one_is_refused_whatever_the_request_names) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 50000);
  const EvaluationResult cool = world.evaluate();
  world.observe(1, 79999);
  // The caller fills in the revision that is current now.
  auto request = world.publication(cool);
  request.basis_revision = world.engine().fencing().revision;
  TZM_CHECK_ERR(world.engine().commit_evaluation(request), ErrorCode::StaleEvaluation);
  world.evaluate_and_publish();
  TZM_CHECK_EQ(world.level(1), 8U);
}

TZM_TEST(evaluation, an_identifier_used_twice_means_the_later_one) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  world.observe(1, 79999);
  auto question = world.question();
  // The reading has expired by the first question, not by the second.
  world.clock.advance(Nanoseconds{61 * tzm_test::kSecondNs});
  const auto expired = world.engine().evaluate(question);
  TZM_REQUIRE_OK(expired);
  world.clock.set(Timestamp{world.clock.now().value - 60 * tzm_test::kSecondNs});
  const auto usable = world.engine().evaluate(question);
  TZM_REQUIRE_OK(usable);
  TZM_REQUIRE(usable.value().find(ZoneId::from_value(1))->derating_after.published_level == 8U);
  TZM_REQUIRE_OK(world.engine().commit_evaluation(world.publication(usable.value())));
  TZM_CHECK_EQ(world.level(1), 8U);
}

TZM_TEST(evaluation, a_question_has_a_ceiling) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  auto question = world.question();
  question.zones.assign(kMaxZonesPerEvaluation + 1, ZoneId::from_value(1));
  TZM_CHECK_ERR(world.engine().evaluate(question), ErrorCode::TooManyZones);
}
