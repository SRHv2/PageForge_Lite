cmake_minimum_required(VERSION 3.14)
project(PageForgeLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---- Options -------------------------------------------------------------

option(PAGEFORGE_BUILD_TESTS "Build the GoogleTest suite" ON)
option(PAGEFORGE_ASAN "Build with AddressSanitizer" OFF)

add_compile_options(-Wall -Wextra)

if(PAGEFORGE_ASAN)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
endif()

# ---- Core library (shared by sim and, later, the index simulators) -------

add_library(pageforge_core
  src/trace.cpp
  src/buffer_pool.cpp
  src/lru.cpp
  src/clock.cpp
  src/lru2.cpp
  src/arc.cpp
  src/policy_factory.cpp
  src/ops.cpp
  src/extendible_hash.cpp
  src/bplus_tree.cpp
)
target_include_directories(pageforge_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# ---- sim executable ------------------------------------------------------

add_executable(sim src/sim_main.cpp)
target_link_libraries(sim PRIVATE pageforge_core)

# ---- index_sim executable ------------------------------------------------

add_executable(index_sim src/index_sim_main.cpp)
target_link_libraries(index_sim PRIVATE pageforge_core)

# ---- Tests ---------------------------------------------------------------

if(PAGEFORGE_BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG release-1.12.1
  )
  # Don't let GoogleTest override our compiler/linker settings on Windows.
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(pageforge_tests tests/test_part1.cpp tests/test_part2.cpp
                 tests/test_part3.cpp tests/test_part4.cpp)
  target_link_libraries(pageforge_tests PRIVATE pageforge_core GTest::gtest_main)
  target_compile_definitions(pageforge_tests PRIVATE
    PAGEFORGE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/traces"
    PAGEFORGE_EXPECTED_DIR="${CMAKE_CURRENT_SOURCE_DIR}/expected")

  include(GoogleTest)
  gtest_discover_tests(pageforge_tests)
endif()
