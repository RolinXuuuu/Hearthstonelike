cmake_minimum_required(VERSION 3.25)
project(ember_battle LANGUAGES CXX)

add_library(battle STATIC
  content/roster.cpp
  state/state.cpp
  core/game.cpp
  core/commands.cpp
  core/queries.cpp
  core/pricing.cpp
  core/queue.cpp
  core/units.cpp
  core/resources.cpp
  core/damage.cpp
  core/turns.cpp
  core/effects.cpp
  core/combat.cpp
  core/decisions.cpp
  core/legacy.cpp
  core/listeners.cpp
  core/mechanics.cpp
  core/offers.cpp
  core/piles.cpp
  core/secrets.cpp
  core/special.cpp
  core/zones.cpp)
target_compile_features(battle PUBLIC cxx_std_23)
target_include_directories(battle PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
set_target_properties(battle PROPERTIES CXX_EXTENSIONS OFF)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(MSVC)
    target_compile_options(battle PUBLIC /utf-8 /permissive- /Zc:__cplusplus PRIVATE /bigobj)
  endif()
endif()
if(BUILD_TESTING)
  find_package(Threads REQUIRED)
  add_executable(battle_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../../tests/battle/engine.cpp")
  target_link_libraries(battle_tests PRIVATE battle Threads::Threads)
  add_test(NAME battle_contract COMMAND battle_tests)
endif()
