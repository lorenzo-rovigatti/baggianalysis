cmake_minimum_required(VERSION 3.18)
project(baggianalysis LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
	set(BA_IS_TOP_LEVEL ON)
else()
	set(BA_IS_TOP_LEVEL OFF)
endif()

option(BA_BUILD_PYTHON "Build the Python extension module" ON)
option(BA_BUILD_TESTS "Build the C++ unit tests" ${BA_IS_TOP_LEVEL})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# bundled dependencies
add_subdirectory(extern/spdlog EXCLUDE_FROM_ALL)
set_target_properties(spdlog PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_subdirectory(core)

if(BA_BUILD_PYTHON)
	add_subdirectory(python)
endif()

if(BA_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests/cpp)
endif()
