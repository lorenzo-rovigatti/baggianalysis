/*
 * Box.h
 *
 * The simulation box. Only orthorhombic boxes are supported for now, but every PBC-related operation goes through this
 * class, so that triclinic boxes can be added later without touching the code that uses it.
 */

#ifndef BAGGIANALYSIS_DATA_BOX_H_
#define BAGGIANALYSIS_DATA_BOX_H_

#include "../defs.h"

#include <glm/common.hpp>

#include <cmath>

namespace ba {

class Box {
public:
	/// An unset box: all edges have zero length. PBC operations on an unset box are meaningless
	Box() = default;

	/**
	 * @brief Build a box from its edge vectors (the columns of h) and its origin (the corner with the smallest coordinates)
	 *
	 * Throws if the box is not orthorhombic (that is, if h is not diagonal) or if any edge has a non-positive length.
	 */
	Box(const mat3 &h, const vec3 &origin = vec3(0.));

	/// Build an orthorhombic box with the given edge lengths, whose corner with the smallest coordinates is at origin
	static Box orthorhombic(const vec3 &lengths, const vec3 &origin = vec3(0.));

	/// True if the box has been set (that is, its edges have non-zero length)
	bool is_set() const {
		return _is_set;
	}

	bool is_orthorhombic() const {
		return true;
	}

	/// The box matrix, whose columns are the edge vectors
	const mat3 &matrix() const {
		return _h;
	}

	/// The position of the corner with the smallest coordinates
	const vec3 &origin() const {
		return _origin;
	}

	/// The edge lengths
	const vec3 &lengths() const {
		return _lengths;
	}

	double volume() const {
		return _lengths.x * _lengths.y * _lengths.z;
	}

	/// The periodic image of the given distance vector that has the smallest length
	vec3 minimum_image(const vec3 &delta) const {
		vec3 shifts = delta * _inverse_lengths;
		for(int d = 0; d < 3; d++) {
			shifts[d] = _round(shifts[d]);
		}
		return delta - shifts * _lengths;
	}

	/// The periodic image of the given position that lies inside the box, i.e. in [origin, origin + lengths)
	vec3 wrap(const vec3 &position) const {
		vec3 rel = position - _origin;
		return position - glm::floor(rel / _lengths) * _lengths;
	}

	bool operator==(const Box &other) const {
		return _h == other._h && _origin == other._origin;
	}

	bool operator!=(const Box &other) const {
		return !(*this == other);
	}

private:
	/// Round to the nearest integer (ties to even). It is inlined, unlike std::round, since it is used in hot loops
	static double _round(double x) {
#if defined(__FAST_MATH__)
		// the trick below relies on IEEE arithmetic, which -ffast-math does not guarantee
		return std::nearbyint(x);
#else
		// adding and subtracting 1.5 * 2^52 rounds to an integer in the current (round-to-nearest) mode. It is exact
		// for |x| < 2^51, which is far beyond any meaningful minimum-image shift
		constexpr double magic = 6755399441055744.0;
		if(x > 2251799813685248.0 || x < -2251799813685248.0) {
			return x;
		}
		return (x + magic) - magic;
#endif
	}

	mat3 _h = mat3(0.);
	vec3 _origin = vec3(0.);
	vec3 _lengths = vec3(0.);
	vec3 _inverse_lengths = vec3(0.);
	bool _is_set = false;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_BOX_H_ */
