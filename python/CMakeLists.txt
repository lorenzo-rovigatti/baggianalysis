# The baggianalysis._core extension module: a thin nanobind layer on top of the core library.

find_package(Python 3.9 REQUIRED COMPONENTS Interpreter Development.Module)

# nanobind is a build requirement (see pyproject.toml); ask the Python package where its CMake files are
execute_process(
	COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
	OUTPUT_STRIP_TRAILING_WHITESPACE
	OUTPUT_VARIABLE nanobind_ROOT
	RESULT_VARIABLE nanobind_NOT_FOUND
)
if(nanobind_NOT_FOUND)
	message(FATAL_ERROR "nanobind not found by ${Python_EXECUTABLE}. Install it with 'pip install nanobind', or set -DBA_BUILD_PYTHON=OFF to build the C++ core only")
endif()
find_package(nanobind CONFIG REQUIRED)

nanobind_add_module(_core
	bindings/module.cpp
	bindings/numpy_utils.cpp
	bindings/bind_analysis.cpp
	bindings/bind_box.cpp
	bindings/bind_frame.cpp
	bindings/bind_io.cpp
	bindings/bind_logger.cpp
	bindings/bind_topology.cpp
)
target_link_libraries(_core PRIVATE baggianalysis::core)

install(TARGETS _core LIBRARY DESTINATION baggianalysis)
