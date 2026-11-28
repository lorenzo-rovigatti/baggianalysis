/*
 * Builder.h
 *
 * A mutable, particle-by-particle representation of a system, used to build and edit frames and topologies. Call
 * build() to obtain a Frame (with its Topology attached).
 */

#ifndef BAGGIANALYSIS_DATA_BUILDER_H_
#define BAGGIANALYSIS_DATA_BUILDER_H_

#include "Frame.h"
#include "Topology.h"

#include <unordered_set>

namespace ba {

class Builder {
public:
	explicit Builder(const Box &box = Box());

	/**
	 * @brief Create a builder that contains a copy of the given frame.
	 *
	 * All properties, the per-frame data and the topology (if any) are copied. The type map is copied too, so that
	 * adding types to the builder does not change the frame's type map.
	 */
	static Builder from_frame(const Frame &frame);

	/// The number of particles
	std::size_t N() const;

	const Box &box() const {
		return _box;
	}

	void set_box(const Box &box) {
		_box = box;
	}

	double time() const {
		return _time;
	}

	void set_time(double time) {
		_time = time;
	}

	const std::optional<int64_t> &step() const {
		return _step;
	}

	void set_step(std::optional<int64_t> step) {
		_step = step;
	}

	Attributes &attributes() {
		return _attributes;
	}

	const TypeMap &type_map() const {
		return *_type_map;
	}

	/**
	 * @brief Add a particle and return its row index.
	 *
	 * All properties other than positions, types and ids are set to zero for the new particle. If no id is given,
	 * the particle gets the largest id in use plus one. Throws if the given id is already in use.
	 */
	std::size_t add_particle(const std::string &type, const vec3 &position, std::optional<int64_t> id = std::nullopt);

	/**
	 * @brief Remove the particles with the given row indices.
	 *
	 * The remaining particles keep their relative order and are re-indexed contiguously. Links that involve any removed
	 * particle are removed; the others are updated to the new indices. Throws if any index is out of range.
	 */
	void remove_particles(const std::vector<int64_t> &rows);

	/// Add a bond between the particles with the given row indices and return its index
	std::size_t add_bond(int64_t p, int64_t q, const std::string &type = Bonds::DEFAULT_TYPE);
	std::size_t add_angle(int64_t p, int64_t q, int64_t r, const std::string &type = Angles::DEFAULT_TYPE);
	std::size_t add_dihedral(int64_t p, int64_t q, int64_t r, int64_t s, const std::string &type = Dihedrals::DEFAULT_TYPE);
	std::size_t add_improper(int64_t p, int64_t q, int64_t r, int64_t s, const std::string &type = Impropers::DEFAULT_TYPE);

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

	/// Build a new frame (with a topology attached) out of the current state. The builder is left unchanged
	std::shared_ptr<Frame> build() const;

private:
	void _check_row(int64_t row) const;
	template<std::size_t K>
	std::size_t _add_link(LinkList<K> &links, const std::array<int64_t, K> &particles, const std::string &type);

	Box _box;
	double _time = 0.;
	std::optional<int64_t> _step;
	Attributes _attributes;
	std::shared_ptr<TypeMap> _type_map;
	std::map<std::string, std::shared_ptr<Property>> _properties;
	std::unordered_set<int64_t> _ids_in_use;
	int64_t _max_id = -1;

	Bonds _bonds;
	Angles _angles;
	Dihedrals _dihedrals;
	Impropers _impropers;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_BUILDER_H_ */
