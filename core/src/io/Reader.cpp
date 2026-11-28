/*
 * Reader.cpp
 */

#include <baggianalysis/io/Reader.h>

#include <spdlog/fmt/fmt.h>

namespace ba {

std::vector<std::optional<int64_t>> Reader::steps() {
	std::vector<std::optional<int64_t>> result;
	for(std::size_t i = 0; i < n_frames(); i++) {
		result.push_back(read_frame(i)->step());
	}
	return result;
}

std::vector<double> Reader::times() {
	std::vector<double> result;
	for(std::size_t i = 0; i < n_frames(); i++) {
		result.push_back(read_frame(i)->time());
	}
	return result;
}

void Reader::_check_index(std::size_t i) {
	if(i >= n_frames()) {
		throw std::out_of_range(fmt::format("Frame index {} is out of range (the trajectory contains {} frames)", i, n_frames()));
	}
}

} /* namespace ba */
