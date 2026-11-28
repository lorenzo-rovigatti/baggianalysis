/*
 * Box.cpp
 */

#include <baggianalysis/data/Box.h>

#include <spdlog/fmt/fmt.h>

namespace ba {

Box::Box(const mat3 &h, const vec3 &origin) :
				_h(h),
				_origin(origin) {
	for(int col = 0; col < 3; col++) {
		for(int row = 0; row < 3; row++) {
			if(row != col && h[col][row] != 0.) {
				throw std::invalid_argument("Only orthorhombic boxes are supported: the box matrix must be diagonal");
			}
		}
		if(!(h[col][col] > 0.)) {
			throw std::invalid_argument(fmt::format("Box edges must have positive lengths (edge {} has length {})", col, h[col][col]));
		}
	}

	_lengths = vec3(h[0][0], h[1][1], h[2][2]);
	_inverse_lengths = 1. / _lengths;
	_is_set = true;
}

Box Box::orthorhombic(const vec3 &lengths, const vec3 &origin) {
	mat3 h(0.);
	h[0][0] = lengths.x;
	h[1][1] = lengths.y;
	h[2][2] = lengths.z;
	return Box(h, origin);
}

} /* namespace ba */
