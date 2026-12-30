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

// Opening, creating and reading the durable store.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <span>
#include <thread>
#include <vector>

#include "world.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace thermal_zone_manager;
using tzm_test::World;

TZM_TEST(store, an_undeclared_provenance_does_not_make_it_unreadable) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  world.declare({World::zone(1)});
  auto observation = world.observation(1, 50000);
  observation.provenance = static_cast<ProvenanceKind>(77);
  TZM_CHECK_ERR(world.engine().ingest_observation(observation), ErrorCode::InvalidArgument);
  world.observe(1, 50000);
  TZM_CHECK(world.reopen() == ErrorCode::Ok);
}

TZM_TEST(store, a_handle_it_cannot_record_is_refused) {
  World world;
  TZM_REQUIRE(world.open() == ErrorCode::Ok);
  auto large = World::zone(1);
  large.id = ZoneId::from_value((1ULL << 32) + 1);
  TZM_CHECK_ERR(world.engine().apply_configuration(world.declaration({World::zone(2), large})),
                ErrorCode::InvalidArgument);
  large.id = ZoneId::from_value((1ULL << 32) - 1);
  world.declare({World::zone(2), large});
  TZM_REQUIRE(world.reopen() == ErrorCode::Ok);
  TZM_CHECK(world.engine().configuration().find(large.id) != nullptr);
}

#if defined(_WIN32)
TZM_TEST(store, one_that_appeared_while_an_opener_waited_is_kept) {
  // Another process holds the lock of an empty folder and creates the store.
  World other;
  TZM_REQUIRE(other.open() == ErrorCode::Ok);
  other.declare({World::zone(7)});
  other.owned.reset();

  World world;
  world.options.lock_wait = Nanoseconds{20 * tzm_test::kSecondNs};
  std::filesystem::create_directories(world.scratch.path() / "store");
  const HANDLE lock =
      CreateFileW((world.scratch.path() / "store" / "thermal-zones.lock").c_str(),
                  GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                  OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  TZM_REQUIRE(lock != INVALID_HANDLE_VALUE);
  OVERLAPPED range{};
  TZM_REQUIRE(LockFileEx(lock, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0,
                         &range) != 0);
  ErrorCode opened = ErrorCode::Internal;
  std::thread opener([&]() { opened = world.open(); });
  // The opener has looked at the empty folder by then and waits for the lock.
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  std::filesystem::copy_file(other.scratch.path() / "store" / "thermal-zones.tzm",
                             world.scratch.path() / "store" / "thermal-zones.tzm");
  UnlockFileEx(lock, 0, 1, 0, &range);
  CloseHandle(lock);
  opener.join();
  TZM_REQUIRE(opened == ErrorCode::Ok);
  TZM_CHECK_EQ(world.engine().configuration().zone_count(), std::size_t{1});
  TZM_CHECK(world.engine().recovery_report().store_existed);
}
#endif

TZM_TEST(store, a_reader_beside_a_busy_writer_sees_one_generation) {
  const tzm_test::Scratch scratch;
  constexpr std::size_t kPayload = 256U * 1024U;
  std::vector<std::byte> payload(kPayload, std::byte{1});
  StoreOptions options;
  options.root = scratch.file("store");
  options.access = StoreAccess::ReadWrite;
  options.create_if_missing = true;
  options.slot_capacity = kMinStoreSlotPayload;
  std::vector<std::byte> header;
  {
    const auto created = DurableStore::open(options);
    TZM_REQUIRE_OK(created);
    for (int generation = 1; generation <= 2; ++generation) {
      CommitRequest request;
      request.payload = payload;
      request.epoch = ControlPlaneEpoch::first();
      request.incarnation = ControllerIncarnation::first();
      request.revision = StoreRevision::from_value(static_cast<std::uint64_t>(generation));
      TZM_REQUIRE_OK(created.value()->commit(request));
    }
  }
  const std::string path = scratch.file("store/thermal-zones.tzm");
  const std::string bytes = tzm_test::file_bytes(path);
  for (std::size_t index = 0; index < kStoreSlotHeaderBytes; ++index) {
    header.push_back(static_cast<std::byte>(bytes[kStoreHeaderBytes + index]));
  }

  // A writer on a device that costs no time. It keeps the protocol: the slot
  // that is not published, its payload first, its header second.
  std::atomic<bool> stop{false};
  std::atomic<std::uint64_t> published{2};
  std::thread writer([&]() {
    std::fstream file;
    file.rdbuf()->pubsetbuf(nullptr, 0);
    file.open(tzm_test::from_utf8(path), std::ios::in | std::ios::out | std::ios::binary);
    for (std::uint64_t commit = 3; !stop.load(); ++commit) {
      std::fill(payload.begin(), payload.end(), static_cast<std::byte>(commit & 0xFFU));
      const std::span<std::byte> fields(header);
      store_u64_le(fields.subspan(8, 8), commit);
      store_u64_le(fields.subspan(16, 8), commit);
      store_u32_le(fields.subspan(68, 4), crc32c(payload));
      store_u32_le(fields.subspan(72, 4), crc32c(fields.first(72)));
      const std::size_t slot =
          kStoreHeaderBytes +
          (commit % 2 == 1 ? 0 : kStoreSlotHeaderBytes + kMinStoreSlotPayload);
      const auto put = [&file](std::size_t at, const std::vector<std::byte>& data) {
        file.seekp(static_cast<std::streamoff>(at));
        file.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
        file.flush();
      };
      put(slot + kStoreSlotHeaderBytes, payload);
      put(slot, header);
      published.store(commit);
    }
  });
  options.access = StoreAccess::ReadOnly;
  options.create_if_missing = false;
  int refused = 0;
  int behind = 0;
  int mixed = 0;
  for (int view = 0; view < 1500; ++view) {
    const std::uint64_t before = published.load();
    const auto reader = DurableStore::open(options);
    if (!reader.ok()) {
      refused += reader.error().code() == ErrorCode::StoreBusy ? 0 : 1;
      continue;
    }
    const std::uint64_t seen = reader.value()->fencing().commit.raw();
    behind += seen < before ? 1 : 0;
    const auto content = reader.value()->payload();
    mixed += std::count(content.begin(), content.end(), content.front()) ==
                     static_cast<std::ptrdiff_t>(content.size())
                 ? 0
                 : 1;
  }
  stop.store(true);
  writer.join();
  TZM_CHECK_EQ(refused, 0);
  TZM_CHECK_EQ(behind, 0);
  TZM_CHECK_EQ(mixed, 0);
}
