cmake_minimum_required(VERSION 3.14)
project(pimhash VERSION 0.0.1 LANGUAGES C CXX)

include(CMakePrintHelpers)

set(CMAKE_CXX_STANDARD 20)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif ()

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")
endif ()

MESSAGE(STATUS "CMAKE_BUILD_TYPE: " ${CMAKE_BUILD_TYPE})

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
if (${CMAKE_BUILD_TYPE} STREQUAL "Debug")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-parameter -Wno-maybe-uninitialized")
endif()

if(UNIX)
  execute_process(
    COMMAND dpu-pkg-config --cflags dpu
    OUTPUT_VARIABLE DPU_INCLUDES
  )
endif()
string(STRIP ${DPU_INCLUDES} DPU_INCLUDES)

if(UNIX)
  execute_process(
    COMMAND dpu-pkg-config --libs dpu
    OUTPUT_VARIABLE DPU_LIBS
  )
endif()
string(STRIP ${DPU_LIBS} DPU_LIBS)

if (CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "x86_64") # If working on x86_64
  MESSAGE(STATUS "Compiling with flags: -march=native -mbmi2 -msse4.2")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -march=native") 
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mbmi2 -msse4.2") # for hardware popcount and pdep
endif()

if (UNIX)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${DPU_INCLUDES}")
  if (${CMAKE_BUILD_TYPE} STREQUAL "Debug")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -ggdb")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-parameter -Wno-maybe-uninitialized")
  endif()
  if (PIMHASH_USE_SANITIZERS)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -fno-omit-frame-pointer")
  endif()
endif()

# fetch latest argparse
include(FetchContent)

FetchContent_Declare(
    argparse
    GIT_REPOSITORY https://github.com/yhhshb/argparse.git
)
FetchContent_MakeAvailable(argparse)

FetchContent_Declare(
  biolib-lib
  GIT_REPOSITORY https://github.com/yhhshb/biolib
  GIT_TAG dev
)
FetchContent_MakeAvailable(biolib-lib)

include_directories(${PROJECT_SOURCE_DIR})
include_directories(${PROJECT_SOURCE_DIR}/bundled/BuRR)

set(PIMHASH_SOURCES
  src/build.cpp
  src/pimhash.cpp
  src/ribbon_wrapper.cpp
  src/utils.cpp
  src/cuckoo_builder_cpu.c
  src/hash_squeezer.c
  dpu/src/cuckoo_common.c
  dpu/src/pengyhash32.c
)

add_subdirectory(bundled/BuRR)
add_executable(pimhash src/main.cpp ${PIMHASH_SOURCES})
add_executable(burr_test tests/test_burr.cpp ${PIMHASH_SOURCES})
target_link_libraries(pimhash PRIVATE biolib::biolib argparse BuRR -L/usr/lib ${DPU_LIBS}) # workaround for dpu-pkg-config not outputting -L options
target_link_libraries(burr_test PRIVATE biolib::biolib argparse BuRR)

# Tests------------------------------------------------------------------------

# add_executable(std_hash_table benchmarks/202307xx_delivrable/std_hash_table.cpp)
# target_link_libraries(std_hash_table)
# add_executable(khash_hash_table benchmarks/202307xx_delivrable/khash_hash_table.cpp)