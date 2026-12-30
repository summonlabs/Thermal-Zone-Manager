# One program for each promise of the README.  Every case makes its files in a
# folder nobody else uses (scratch.hpp).  No case has a time limit.
set(TZM_SUPPORT ${PROJECT_SOURCE_DIR}/tests/support)
add_library(tzm_contract_support STATIC
  ${TZM_SUPPORT}/test_harness.cpp
  ${TZM_SUPPORT}/test_process.cpp)
target_link_libraries(tzm_contract_support PUBLIC ThermalZoneManager::thermal_zone_manager)
target_include_directories(tzm_contract_support PUBLIC ${TZM_SUPPORT} ${PROJECT_SOURCE_DIR}/tests)
tzm_configure_target(tzm_contract_support)

foreach(subject IN ITEMS store recovery paths lock declaration precedence observation coupling
                         derating commands evaluation threads model tool)
  set(contract_target test_contract_${subject})
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${contract_target}.cpp")
    continue()
  endif()
  if(subject STREQUAL "tool" AND NOT TARGET tzm)
    continue()
  endif()
  add_executable(${contract_target} ${contract_target}.cpp contract_main.cpp end_children.cpp)
  target_link_libraries(${contract_target} PRIVATE tzm_contract_support)
  # Beside the library, which may be a DLL.
  set_target_properties(${contract_target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
  if(TARGET tzm)
    target_compile_definitions(${contract_target} PRIVATE "PROGRAM_TZM=\"$<TARGET_FILE:tzm>\"")
  endif()
  tzm_configure_target(${contract_target})
  add_test(NAME tzm.contract.${subject} COMMAND ${contract_target})
endforeach()
