/*
 * TypeMap.h
 *
 * Bidirectional map between type names and integer type ids (the position of the name in the list).
 *
 * A TypeMap is append-only: once a name has been assigned an id, the id never changes. This makes it safe to share a
 * single TypeMap among all the frames of a trajectory, even if new types show up while the trajectory is being read.
 */

#ifndef BAGGIANALYSIS_DATA_TYPEMAP_H_
#define BAGGIANALYSIS_DATA_TYPEMAP_H_

#include "../defs.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ba {

class TypeMap {
public:
	TypeMap() = default;
	/// Build a map from a list of names, which must be unique. The id of each name is its position in the list
	explicit TypeMap(const std::vector<std::string> &names);

	/// The number of types
	std::size_t size() const {
		return _names.size();
	}

	bool contains(const std::string &name) const;

	/// The id of the given name. Throws NotFoundError if the name is not in the map
	int32_t id(const std::string &name) const;

	/// The id of the given name, which is added to the map if it is not already there
	int32_t add(const std::string &name);

	/// The name with the given id. Throws if the id is out of range
	const std::string &name(int32_t id) const;

	const std::vector<std::string> &names() const {
		return _names;
	}

	bool operator==(const TypeMap &other) const {
		return _names == other._names;
	}

private:
	std::vector<std::string> _names;
	std::unordered_map<std::string, int32_t> _ids;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_TYPEMAP_H_ */
