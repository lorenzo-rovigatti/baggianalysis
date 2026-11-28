/*
 * Topology.h
 *
 * The connectivity of a system: bonds, angles, dihedrals and impropers, stored as arrays of particle (row) indices.
 * A Topology is immutable: use the Builder to change it.
 */

#ifndef BAGGIANALYSIS_DATA_TOPOLOGY_H_
#define BAGGIANALYSIS_DATA_TOPOLOGY_H_

#include "TypeMap.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ba {

/**
 * @brief A list of links, each involving K particles, with a type per link.
 *
 * Particles are identified by their row index in the frame, not by their id. Duplicate links are allowed.
 */
template<std::size_t K>
struct LinkList {
	static constexpr std::size_t arity = K;
	/// The name of the type that links get when no type is given
	static constexpr const char *DEFAULT_TYPE = "1";

	std::vector<std::array<int64_t, K>> particles;
	std::vector<int32_t> types;
	TypeMap type_map;

	std::size_t size() const {
		return particles.size();
	}

	bool empty() const {
		return particles.empty();
	}

	/// Append a link, adding its type to the type map if needed
	void add(const std::array<int64_t, K> &link, const std::string &type = DEFAULT_TYPE) {
		particles.push_back(link);
		types.push_back(type_map.add(type));
	}
};

// links are viewed as [M, K] arrays of int64
static_assert(sizeof(std::array<int64_t, 2>) == 2 * sizeof(int64_t) && sizeof(std::array<int64_t, 4>) == 4 * sizeof(int64_t), "std::array must be contiguous");

using Bonds = LinkList<2>;
using Angles = LinkList<3>;
using Dihedrals = LinkList<4>;
using Impropers = LinkList<4>;

class Topology {
public:
	/**
	 * @brief Build the topology of a system of n_particles particles.
	 *
	 * Links with no types (empty types vector) all get the first type of their type map, which is set to "1" if the
	 * map is empty. Throws if any particle index is out of range, or if any type id is not in the corresponding map.
	 */
	explicit Topology(std::size_t n_particles, Bonds bonds = {}, Angles angles = {}, Dihedrals dihedrals = {}, Impropers impropers = {});

	/// The number of particles the topology refers to
	std::size_t n_particles() const {
		return _n_particles;
	}

	const Bonds &bonds() const {
		return _bonds;
	}

	const Angles &angles() const {
		return _angles;
	}

	const Dihedrals &dihedrals() const {
		return _dihedrals;
	}

	const Impropers &impropers() const {
		return _impropers;
	}

	/**
	 * @brief The molecule each particle belongs to.
	 *
	 * Molecules are the connected components of the bond graph (angles, dihedrals and impropers are not considered).
	 * Molecule ids are assigned in order of the lowest particle index they contain, so particle 0 is always in
	 * molecule 0. A particle without bonds is a molecule of its own.
	 */
	const std::vector<int64_t> &molecule_ids() const {
		return _molecule_ids;
	}

	std::size_t n_molecules() const {
		return _n_molecules;
	}

private:
	template<std::size_t K>
	void _validate(LinkList<K> &links, const char *kind);
	void _compute_molecules();

	std::size_t _n_particles;
	Bonds _bonds;
	Angles _angles;
	Dihedrals _dihedrals;
	Impropers _impropers;
	std::vector<int64_t> _molecule_ids;
	std::size_t _n_molecules = 0;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_TOPOLOGY_H_ */
