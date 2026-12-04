cmake_minimum_required(VERSION 3.16)
project(pathtracer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_executable(pathtracer src/main.cpp)
option(NATIVE "optimize for this machine's CPU" ON)
target_compile_options(pathtracer PRIVATE -Wall -Wextra -O3)
if(NATIVE)
  target_compile_options(pathtracer PRIVATE -march=native)
endif()
target_link_libraries(pathtracer PRIVATE Threads::Threads)

enable_testing()
add_executable(tests tests/tests.cpp)
target_compile_options(tests PRIVATE -Wall -Wextra -O2)
target_link_libraries(tests PRIVATE Threads::Threads)
add_test(NAME tests COMMAND tests)
