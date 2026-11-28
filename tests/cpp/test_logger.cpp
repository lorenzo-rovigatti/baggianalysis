#include <doctest/doctest.h>

#include <baggianalysis/utils/Logger.h>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using ba::Logger;

namespace {

std::string read_file(const fs::path &path) {
	std::ifstream in(path);
	std::stringstream ss;
	ss << in.rdbuf();
	return ss.str();
}

} // namespace

TEST_CASE("Logger: FILE mode writes formatted messages to the given file") {
	fs::path path = fs::temp_directory_path() / "ba_core_tests_logger.txt";
	fs::remove(path);

	Logger::set_logging_mode(Logger::LogMode::FILE, path.string());
	CHECK(Logger::logging_mode() == Logger::LogMode::FILE);
	BA_INFO("answer = {}", 42);
	BA_WARNING("a {}", "warning");

	// switching mode releases the file
	Logger::set_logging_mode(Logger::LogMode::SILENT);

	std::string contents = read_file(path);
	CHECK(contents.find("answer = 42") != std::string::npos);
	CHECK(contents.find("a warning") != std::string::npos);

	fs::remove(path);
}

TEST_CASE("Logger: SILENT mode accepts messages without output") {
	Logger::set_logging_mode(Logger::LogMode::SILENT);
	CHECK(Logger::logging_mode() == Logger::LogMode::SILENT);
	BA_INFO("this goes nowhere");
	CHECK(Logger::logger() != nullptr);
}

TEST_CASE("Logger: critical messages do not terminate the program") {
	Logger::set_logging_mode(Logger::LogMode::SILENT);
	BA_CRITICAL("critical, but the library must not call exit()");
	CHECK(true);
}
