# C++ unit tests of the core library (doctest)

add_executable(ba_core_tests
	main.cpp
	test_box.cpp
	test_frame.cpp
	test_io.cpp
	test_kernels.cpp
	test_logger.cpp
	test_observables.cpp
	test_topology.cpp
)
target_link_libraries(ba_core_tests PRIVATE baggianalysis::core)
# lets doctest print standard types (e.g. shared_ptr) through the real <ostream>
target_compile_definitions(ba_core_tests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)

add_test(NAME core_tests COMMAND ba_core_tests)
