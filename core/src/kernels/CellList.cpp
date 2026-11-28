/*
 * CellList.cpp
 */

#include <baggianalysis/kernels/CellList.h>

#include <glm/common.hpp>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ba {

const std::array<std::array<int, 3>, 13> CellList::HALF_SHELL = { {
	{ 1, 0, 0 },
	{ -1, 1, 0 }, { 0, 1, 0 }, { 1, 1, 0 },
	{ -1, -1, 1 }, { 0, -1, 1 }, { 1, -1, 1 },
	{ -1, 0, 1 }, { 0, 0, 1 }, { 1, 0, 1 },
	{ -1, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }
} };

CellList::CellList(const Box &box, Span<const vec3> positions, double cutoff, const std::vector<int64_t> *particles) :
				_box(box),
				_positions(positions),
				_cutoff_sqr(cutoff * cutoff) {
	if(!box.is_set()) {
		throw std::invalid_argument("Cell lists need a box");
	}
	if(!(cutoff > 0.)) {
		throw std::invalid_argument(fmt::format("The cutoff must be positive (got {})", cutoff));
	}
	const vec3 &lengths = box.lengths();
	double smallest_side = std::min({ lengths.x, lengths.y, lengths.z });
	if(cutoff > smallest_side / 2. * (1. + 1e-12)) {
		throw std::invalid_argument(fmt::format("The cutoff ({}) cannot exceed half the smallest box side ({})", cutoff, smallest_side / 2.));
	}

	if(particles != nullptr) {
		_particles = *particles;
		for(auto i : _particles) {
			if(i < 0 || static_cast<std::size_t>(i) >= positions.size()) {
				throw std::out_of_range(fmt::format("Particle index {} is out of range", i));
			}
		}
	}
	else {
		_particles.resize(positions.size());
		std::iota(_particles.begin(), _particles.end(), int64_t(0));
	}

	for(int d = 0; d < 3; d++) {
		_n_cells[d] = static_cast<int>(std::floor(lengths[d] / cutoff));
	}
	_uses_cells = _n_cells[0] >= 3 && _n_cells[1] >= 3 && _n_cells[2] >= 3;
	if(!_uses_cells) {
		return;
	}

	_heads.assign(static_cast<std::size_t>(_n_cells[0]) * _n_cells[1] * _n_cells[2], -1);
	_next.assign(_particles.size(), -1);
	// insert in reverse order, so that each cell lists its particles in increasing order
	for(std::size_t a = _particles.size(); a-- > 0;) {
		vec3 relative = (box.wrap(positions[_particles[a]]) - box.origin()) / lengths;
		int c[3];
		for(int d = 0; d < 3; d++) {
			c[d] = std::clamp(static_cast<int>(relative[d] * _n_cells[d]), 0, _n_cells[d] - 1);
		}
		int cell = _cell_index(c[0], c[1], c[2]);
		_next[a] = _heads[cell];
		_heads[cell] = a;
	}
}

} /* namespace ba */
