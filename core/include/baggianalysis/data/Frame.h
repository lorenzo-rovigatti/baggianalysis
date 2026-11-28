/*
 * Frame.h
 *
 * A single configuration, stored as a table of named per-particle properties plus some per-frame data.
 */

#ifndef BAGGIANALYSIS_DATA_FRAME_H_
#define BAGGIANALYSIS_DATA_FRAME_H_

#include "Box.h"
#include "Property.h"
#include "TypeMap.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ba {

class Topology;

/// Per-frame metadata (e.g. the energies stored in an oxDNA header)
using AttributeValue = std::variant<int64_t, double, std::string>;
using Attributes = std::map<std::string, AttributeValue>;

/// The layout that a property must have
struct PropertySpec {
	DType dtype;
	std::vector<std::size_t> row_shape;
};

/**
 * @brief Return the layout required for a property with a reserved name, or nullptr if the name is not reserved.
 *
 * Reserved names:
 *   - positions (float64, [N, 3]), ids (int64, [N]) and types (int32, [N]), which every frame has
 *   - velocities, angular_velocities (float64, [N, 3])
 *   - masses, charges (float64, [N])
 *   - orientations (float64, [N, 3, 3]): orientations[i, k] is the k-th body axis of particle i in the lab frame
 *     (for oxDNA: a1, a2, a3). A vector v expressed in the body frame of particle i is therefore
 *     v[0] * orientations[i, 0] + v[1] * orientations[i, 1] + v[2] * orientations[i, 2] in the lab frame (in numpy:
 *     v @ orientations[i]). Each orientations[i] is stored in the same memory layout as a glm::dmat3 whose columns
 *     are the body axes.
 */
const PropertySpec *reserved_property_spec(const std::string &name);

class Frame {
public:
	/// The name of the type that particles have in a new frame, unless a type map is given
	static constexpr const char *DEFAULT_TYPE = "0";

	/**
	 * @brief Create a frame with N particles.
	 *
	 * Positions are set to zero, ids to 0, 1, ..., N - 1 and types to 0. If no type map is given, a new one containing
	 * only DEFAULT_TYPE is created.
	 */
	explicit Frame(std::size_t N, std::shared_ptr<TypeMap> type_map = nullptr);

	/// The number of particles
	std::size_t N() const {
		return _N;
	}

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

	/// The integer step, if the frame has one
	const std::optional<int64_t> &step() const {
		return _step;
	}

	void set_step(std::optional<int64_t> step) {
		_step = step;
	}

	Attributes &attributes() {
		return _attributes;
	}

	const Attributes &attributes() const {
		return _attributes;
	}

	const std::shared_ptr<TypeMap> &type_map() const {
		return _type_map;
	}

	/// Set a new type map. Throws if the map is null or does not contain all the type ids used by the particles
	void set_type_map(std::shared_ptr<TypeMap> type_map);

	/// The id of the given type name. Throws if the name is unknown
	int32_t type_id(const std::string &name) const;

	/// The topology, or nullptr if the frame has none
	const std::shared_ptr<const Topology> &topology() const {
		return _topology;
	}

	/// Set the topology (or remove it, if nullptr). Throws if the topology refers to a different number of particles
	void set_topology(std::shared_ptr<const Topology> topology);

	bool has(const std::string &name) const;

	/// The property with the given name. Throws if it does not exist
	std::shared_ptr<Property> property(const std::string &name);
	std::shared_ptr<const Property> property(const std::string &name) const;

	/**
	 * @brief Add a new, zero-initialised property and return it.
	 *
	 * Throws if a property with the same name exists, or if the name is reserved and the layout does not match.
	 */
	std::shared_ptr<Property> add_property(const std::string &name, DType dtype, std::vector<std::size_t> row_shape = {});

	/// Add a new, zero-initialised property with a reserved name (e.g. "velocities") and return it
	std::shared_ptr<Property> add_property(const std::string &name);

	/**
	 * @brief Add a property, replacing the one with the same name, if any.
	 *
	 * The property is stored as is (it is not copied). Throws if its number of rows is not N, or if the name is
	 * reserved and the layout does not match.
	 */
	void set_property(const std::string &name, std::shared_ptr<Property> property);

	/// Remove a property. Throws if it does not exist or if it is one of positions, ids and types
	void remove_property(const std::string &name);

	/// The names of all properties, in alphabetical order
	std::vector<std::string> property_names() const;

	Span<vec3> positions();
	Span<const vec3> positions() const;
	Span<int64_t> ids();
	Span<const int64_t> ids() const;
	Span<int32_t> types();
	Span<const int32_t> types() const;

	/// A float64 property with row shape [3] (e.g. velocities), viewed as vec3s. Throws if the layout does not match
	Span<vec3> vectors(const std::string &name);
	Span<const vec3> vectors(const std::string &name) const;

	/// All the scalars of a property, flattened. Throws if T does not match the dtype
	template<typename T>
	Span<T> values(const std::string &name) {
		auto p = property(name);
		return Span<T>(p->data<T>(), p->size());
	}

	template<typename T>
	Span<const T> values(const std::string &name) const {
		auto p = property(name);
		return Span<const T>(p->data<T>(), p->size());
	}

	/**
	 * @brief A deep copy of the frame.
	 *
	 * Properties and attributes are copied. The type map and the topology are shared, since the former is append-only
	 * and the latter is immutable.
	 */
	std::shared_ptr<Frame> copy() const;

	/**
	 * @brief A new frame that contains only the given rows, in the given order.
	 *
	 * Properties and per-frame data are copied, the type map is shared and the topology (if any) is restricted to the
	 * links whose particles are all selected. Throws if rows contains duplicates or out-of-range indices.
	 */
	std::shared_ptr<Frame> subset(const std::vector<int64_t> &rows) const;

private:
	void _check_layout(const std::string &name, DType dtype, const std::vector<std::size_t> &row_shape) const;

	std::size_t _N;
	Box _box;
	double _time = 0.;
	std::optional<int64_t> _step;
	Attributes _attributes;
	std::shared_ptr<TypeMap> _type_map;
	std::shared_ptr<const Topology> _topology;
	std::map<std::string, std::shared_ptr<Property>> _properties;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_FRAME_H_ */
