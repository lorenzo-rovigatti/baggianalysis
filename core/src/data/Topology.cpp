/*
 * Topology.cpp
 */

#include <baggianalysis/data/Topology.h>

#include <spdlog/fmt/fmt.h>

#include <numeric>
#include <stdexcept>

namespace ba {

Topology::Topology(std::size_t n_particles, Bonds bonds, Angles angles, Dihedrals dihedrals, Impropers impropers) :
				_n_particles(n_particles),
				_bonds(std::move(bonds)),
				_angles(std::move(angles)),
				_dihedrals(std::move(dihedrals)),
				_impropers(std::move(impropers)) {
	_validate(_bonds, "bond");
	_validate(_angles, "angle");
	_validate(_dihedrals, "dihedral");
	_validate(_impropers, "improper");

	_compute_molecules();
}

Topology Topology::subset(const std::vector<int64_t> &rows) const {
	std::vector<int64_t> new_index(_n_particles, -1);
	for(std::size_t k = 0; k < rows.size(); k++) {
		int64_t row = rows[k];
		if(row < 0 || static_cast<std::size_t>(row) >= _n_particles) {
			throw std::out_of_range(fmt::format("Particle index {} is out of range (the topology refers to {} particles)", row, _n_particles));
		}
		if(new_index[row] != -1) {
			throw std::invalid_argument(fmt::format("Particle index {} appears more than once", row));
		}
		new_index[row] = k;
	}

	return Topology(rows.size(), _bonds.remapped(new_index), _angles.remapped(new_index), _dihedrals.remapped(new_index), _impropers.remapped(new_index));
}

template<std::size_t K>
void Topology::_validate(LinkList<K> &links, const char *kind) {
	if(links.types.empty() && !links.particles.empty()) {
		int32_t default_type = (links.type_map.size() == 0) ? links.type_map.add(LinkList<K>::DEFAULT_TYPE) : 0;
		links.types.assign(links.particles.size(), default_type);
	}

	if(links.types.size() != links.particles.size()) {
		throw std::invalid_argument(fmt::format("There are {} {}s but {} {} types", links.particles.size(), kind, links.types.size(), kind));
	}

	for(std::size_t i = 0; i < links.particles.size(); i++) {
		for(auto p : links.particles[i]) {
			if(p < 0 || static_cast<std::size_t>(p) >= _n_particles) {
				throw std::invalid_argument(fmt::format("{} {} involves particle {}, but the topology refers to {} particles", kind, i, p, _n_particles));
			}
		}

		auto type = links.types[i];
		if(type < 0 || static_cast<std::size_t>(type) >= links.type_map.size()) {
			throw std::invalid_argument(fmt::format("{} {} has type id {}, which is not in the {} type map", kind, i, type, kind));
		}
	}
}

void Topology::_compute_molecules() {
	// union-find with path halving
	std::vector<int64_t> parent(_n_particles);
	std::iota(parent.begin(), parent.end(), int64_t(0));

	auto find = [&parent](int64_t x) {
		while(parent[x] != x) {
			parent[x] = parent[parent[x]];
			x = parent[x];
		}
		return x;
	};

	for(const auto &bond : _bonds.particles) {
		int64_t root_a = find(bond[0]);
		int64_t root_b = find(bond[1]);
		if(root_a != root_b) {
			// the smallest index becomes the root, so that roots are the lowest index of each molecule
			if(root_a < root_b) {
				parent[root_b] = root_a;
			}
			else {
				parent[root_a] = root_b;
			}
		}
	}

	// number the molecules in order of their lowest particle index
	_molecule_ids.assign(_n_particles, -1);
	std::vector<int64_t> molecule_of_root(_n_particles, -1);
	_n_molecules = 0;
	for(std::size_t i = 0; i < _n_particles; i++) {
		int64_t root = find(i);
		if(molecule_of_root[root] == -1) {
			molecule_of_root[root] = _n_molecules++;
		}
		_molecule_ids[i] = molecule_of_root[root];
	}
}

} /* namespace ba */
