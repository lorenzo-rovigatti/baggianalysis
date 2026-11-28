/*
 * Logger.cpp
 */

#include <baggianalysis/utils/Logger.h>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/sinks/stdout_sinks.h>

namespace ba {

std::shared_ptr<spdlog::logger> Logger::_spd_logger = nullptr;
Logger::LogMode Logger::_log_mode = Logger::LogMode::STDERR;
std::string Logger::_log_file = "ba_log.txt";

static const char *LOGGER_NAME = "ba_logger";

std::shared_ptr<spdlog::logger> Logger::logger() {
	if(_spd_logger == nullptr) {
		set_logging_mode(_log_mode, _log_file);
	}

	return _spd_logger;
}

void Logger::set_logging_mode(LogMode mode, const std::string &file_path) {
	_log_mode = mode;
	_log_file = file_path;

	// release the previous logger (and, in FILE mode, its file) before creating the new one
	spdlog::drop(LOGGER_NAME);
	_spd_logger = nullptr;

	switch(_log_mode) {
	case LogMode::STDERR:
		_spd_logger = spdlog::stderr_logger_st(LOGGER_NAME);
		break;
	case LogMode::FILE:
		_spd_logger = spdlog::basic_logger_st(LOGGER_NAME, _log_file);
		_spd_logger->flush_on(spdlog::level::trace);
		break;
	case LogMode::SILENT:
		_spd_logger = spdlog::null_logger_st(LOGGER_NAME);
		break;
	}
}

Logger::LogMode Logger::logging_mode() {
	return _log_mode;
}

} /* namespace ba */
