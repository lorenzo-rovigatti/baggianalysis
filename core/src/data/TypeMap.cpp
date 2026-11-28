/*
 * TypeMap.cpp
 */

#include <baggianalysis/data/TypeMap.h>

#include <spdlog/fmt/fmt.h>

#include <stdexcept>

namespace ba {

TypeMap::TypeMap(const std::vector<std::string> &names) {
	for(const auto &name : names) {
		if(contains(name)) {
			throw std::invalid_argument(fmt::format("Type '{}' appears more than once", name));
		}
		add(name);
	}
}

bool TypeMap::contains(const std::string &name) const {
	return _ids.find(name) != _ids.end();
}

int32_t TypeMap::id(const std::string &name) const {
	auto it = _ids.find(name);
	if(it == _ids.end()) {
		throw std::out_of_range(fmt::format("Unknown type '{}'", name));
	}
	return it->second;
}

int32_t TypeMap::add(const std::string &name) {
	auto it = _ids.find(name);
	if(it != _ids.end()) {
		return it->second;
	}

	int32_t new_id = static_cast<int32_t>(_names.size());
	_names.push_back(name);
	_ids.emplace(name, new_id);
	return new_id;
}

const std::string &TypeMap::name(int32_t id) const {
	if(id < 0 || static_cast<std::size_t>(id) >= _names.size()) {
		throw std::out_of_range(fmt::format("Type id {} is out of range (the map contains {} types)", id, _names.size()));
	}
	return _names[id];
}

} /* namespace ba */
