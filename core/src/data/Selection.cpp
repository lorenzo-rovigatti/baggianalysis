/*
 * Selection.cpp
 */

#include <baggianalysis/data/Selection.h>

#include <spdlog/fmt/fmt.h>

#include <numeric>

namespace ba {

Selection select_all(const Frame &frame) {
	Selection selection(frame.N());
	std::iota(selection.begin(), selection.end(), int64_t(0));
	return selection;
}

Selection select_types(const Frame &frame, const std::vector<std::string> &type_names) {
	std::vector<uint8_t> wanted(frame.type_map()->size(), 0);
	for(const auto &name : type_names) {
		wanted[frame.type_id(name)] = 1;
	}

	Selection selection;
	auto types = frame.types();
	for(std::size_t i = 0; i < frame.N(); i++) {
		if(wanted[types[i]]) {
			selection.push_back(i);
		}
	}
	return selection;
}

void check_selection(const Selection &selection, std::size_t N) {
	selection_mask(selection, N);
}

std::vector<uint8_t> selection_mask(const Selection &selection, std::size_t N) {
	std::vector<uint8_t> mask(N, 0);
	for(auto i : selection) {
		if(i < 0 || static_cast<std::size_t>(i) >= N) {
			throw std::out_of_range(fmt::format("Particle index {} is out of range (the frame contains {} particles)", i, N));
		}
		if(mask[i]) {
			throw std::invalid_argument(fmt::format("Particle index {} appears more than once in the selection", i));
		}
		mask[i] = 1;
	}
	return mask;
}

} /* namespace ba */
