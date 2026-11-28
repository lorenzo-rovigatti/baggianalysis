# C++ unit tests of the core library (doctest)

add_executable(ba_core_tests
	main.cpp
	test_logger.cpp
)
target_link_libraries(ba_core_tests PRIVATE baggianalysis::core)

add_test(NAME core_tests COMMAND ba_core_tests)
