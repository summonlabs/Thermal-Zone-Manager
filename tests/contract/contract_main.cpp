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

// Runs the cases of one contract program. "--case <name>" runs that case alone.

#include <string>
#include <vector>

#include "test_harness.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

int main(int argc, char** argv) {
#if defined(_WIN32)
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#endif
  std::string filter;
  if (argc == 3 && std::string(argv[1]) == "--case") {
    filter = std::string(".") + argv[2];
  }
  std::vector<char*> arguments{argv[0]};
  if (!filter.empty()) {
    arguments.push_back(filter.data());
  }
  return tzm_test::run_all(static_cast<int>(arguments.size()), arguments.data());
}
