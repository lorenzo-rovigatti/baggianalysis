/*
 * Logger.h
 *
 * Process-wide logger, backed by spdlog.
 */

#ifndef BAGGIANALYSIS_UTILS_LOGGER_H_
#define BAGGIANALYSIS_UTILS_LOGGER_H_

#include <spdlog/spdlog.h>

#include <memory>
#include <string>

#define BA_CRITICAL ::ba::Logger::logger()->critical
#define BA_ERROR ::ba::Logger::logger()->error
#define BA_WARNING ::ba::Logger::logger()->warn
#define BA_INFO ::ba::Logger::logger()->info
#define BA_DEBUG ::ba::Logger::logger()->debug

namespace ba {

class Logger {
public:
	enum class LogMode {
		STDERR, // log to stderr
		FILE,   // log to a file
		SILENT  // disable logging
	};

	Logger() = delete;

	/// Return the logger, creating it (in the current mode) if needed
	static std::shared_ptr<spdlog::logger> logger();

	/// Set the logging mode. The file path is used only in FILE mode
	static void set_logging_mode(LogMode mode, const std::string &file_path = "ba_log.txt");

	static LogMode logging_mode();

private:
	static std::shared_ptr<spdlog::logger> _spd_logger;
	static LogMode _log_mode;
	static std::string _log_file;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_UTILS_LOGGER_H_ */
