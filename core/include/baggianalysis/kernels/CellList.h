/*
 * CellList.h
 *
 * Linked cell lists to find all pairs of particles closer than a cutoff in O(N) time.
 */

#ifndef BAGGIANALYSIS_KERNELS_CELLLIST_H_
#define BAGGIANALYSIS_KERNELS_CELLLIST_H_

#include "../data/Box.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ba {

class CellList {
public:
	/**
	 * @brief Build the cell list of the given particles.
	 *
	 * @param box the box. It must be set
	 * @param positions the positions of all particles
	 * @param cutoff pairs farther apart than this are ignored. It cannot exceed half the smallest box side, since
	 *        distances are computed with the minimum image convention
	 * @param particles the indices of the particles to consider, or nullptr for all of them
	 *
	 * If the box is too small to contain at least three cells per side, all pairs are checked directly.
	 */
	CellList(const Box &box, Span<const vec3> positions, double cutoff, const std::vector<int64_t> *particles = nullptr);

	/// True if cells are used, false if all pairs are checked directly
	bool uses_cells() const {
		return _uses_cells;
	}

	/**
	 * @brief Call f(i, j, delta, r2) once for every pair of particles closer than the cutoff.
	 *
	 * i < j are particle indices, delta = r_j - r_i (minimum image) and r2 = |delta|^2.
	 */
	template<typename F>
	void for_each_pair(F &&f) const {
		if(!_uses_cells) {
			for(std::size_t a = 0; a < _particles.size(); a++) {
				for(std::size_t b = a + 1; b < _particles.size(); b++) {
					_check_pair(_particles[a], _particles[b], f);
				}
			}
			return;
		}

		for(int cz = 0; cz < _n_cells[2]; cz++) {
			for(int cy = 0; cy < _n_cells[1]; cy++) {
				for(int cx = 0; cx < _n_cells[0]; cx++) {
					int cell = _cell_index(cx, cy, cz);
					for(int64_t a = _heads[cell]; a != -1; a = _next[a]) {
						// pairs within the same cell
						for(int64_t b = _next[a]; b != -1; b = _next[b]) {
							_check_pair(_particles[a], _particles[b], f);
						}
						// pairs with the half of the neighbouring cells that come "after" this one
						for(const auto &offset : HALF_SHELL) {
							int neighbour = _cell_index(_wrap_cell(cx + offset[0], 0), _wrap_cell(cy + offset[1], 1), _wrap_cell(cz + offset[2], 2));
							for(int64_t b = _heads[neighbour]; b != -1; b = _next[b]) {
								_check_pair(_particles[a], _particles[b], f);
							}
						}
					}
				}
			}
		}
	}

private:
	static const std::array<std::array<int, 3>, 13> HALF_SHELL;

	template<typename F>
	void _check_pair(int64_t i, int64_t j, F &f) const {
		vec3 delta = _box.minimum_image(_positions[j] - _positions[i]);
		double r2 = glm::dot(delta, delta);
		if(r2 < _cutoff_sqr) {
			if(i < j) {
				f(i, j, delta, r2);
			}
			else {
				f(j, i, -delta, r2);
			}
		}
	}

	int _cell_index(int cx, int cy, int cz) const {
		return (cz * _n_cells[1] + cy) * _n_cells[0] + cx;
	}

	int _wrap_cell(int c, int dim) const {
		return (c + _n_cells[dim]) % _n_cells[dim];
	}

	Box _box;
	Span<const vec3> _positions;
	double _cutoff_sqr;
	std::vector<int64_t> _particles;
	bool _uses_cells = false;
	std::array<int, 3> _n_cells = { 0, 0, 0 };
	std::vector<int64_t> _heads;
	std::vector<int64_t> _next;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_KERNELS_CELLLIST_H_ */
