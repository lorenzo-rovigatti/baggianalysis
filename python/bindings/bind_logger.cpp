/*
 * bind_logger.cpp
 */

#include "bindings.h"

#include <baggianalysis/utils/Logger.h>

#include <nanobind/stl/string.h>

using namespace nb::literals;

namespace ba::python {

void bind_logger(nb::module_ &m) {
	nb::enum_<Logger::LogMode>(m, "LogMode", "Where baggianalysis sends its log messages.")
		.value("STDERR", Logger::LogMode::STDERR, "Log to the standard error.")
		.value("FILE", Logger::LogMode::FILE, "Log to a file.")
		.value("SILENT", Logger::LogMode::SILENT, "Disable logging.");

	m.def("set_logging_mode", &Logger::set_logging_mode, "mode"_a, "file_path"_a = "ba_log.txt", R"doc(
Set where log messages are sent.

Parameters
----------
mode : LogMode
    STDERR, FILE or SILENT.
file_path : str
    The log file. Used only in FILE mode.
)doc");

	m.def("logging_mode", &Logger::logging_mode, "Return the current logging mode.");
}

} /* namespace ba::python */
