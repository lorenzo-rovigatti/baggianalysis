# The C++ core library. It must never depend on Python or nanobind.

add_library(ba_core STATIC
	src/data/Box.cpp
	src/data/Builder.cpp
	src/data/Frame.cpp
	src/data/Property.cpp
	src/data/Selection.cpp
	src/data/Topology.cpp
	src/data/TypeMap.cpp
	src/io/OxDNAReader.cpp
	src/io/OxDNATopology.cpp
	src/io/Reader.cpp
	src/io/Trajectory.cpp
	src/kernels/CellList.cpp
	src/kernels/pairs.cpp
	src/kernels/reciprocal.cpp
	src/observables/RDF.cpp
	src/observables/StructureFactor.cpp
	src/utils/Logger.cpp
)
add_library(baggianalysis::core ALIAS ba_core)

set_target_properties(ba_core PROPERTIES
	OUTPUT_NAME baggianalysis
	# the static library is linked into the Python extension module
	POSITION_INDEPENDENT_CODE ON
)

target_compile_features(ba_core PUBLIC cxx_std_17)

target_include_directories(ba_core
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_include_directories(ba_core SYSTEM
	PUBLIC
		$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/extern>
)

target_link_libraries(ba_core PUBLIC spdlog::spdlog)

target_compile_options(ba_core PRIVATE
	$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
)
