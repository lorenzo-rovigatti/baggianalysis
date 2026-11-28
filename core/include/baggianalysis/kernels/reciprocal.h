/*
 * reciprocal.h
 *
 * Reciprocal-space kernels: wave vectors compatible with a periodic box, and density modes.
 */

#ifndef BAGGIANALYSIS_KERNELS_RECIPROCAL_H_
#define BAGGIANALYSIS_KERNELS_RECIPROCAL_H_

#include "../data/Frame.h"
#include "../data/Selection.h"

#include <complex>
#include <cstdint>
#include <vector>

namespace ba {

/**
 * @brief The wave vectors compatible with a box, grouped in shells of (almost) equal modulus.
 *
 * Vectors are q = 2 pi (nx / Lx, ny / Ly, nz / Lz), with |q| <= q_max. Only one of q and -q is kept, since they give
 * the same contribution to quantities such as the structure factor. Vectors are sorted by modulus and grouped: a new
 * shell starts whenever a vector is longer than the first vector of the current shell by more than shell_width. Shells
 * whose first vector is shorter than q_min are discarded. Shells with more than max_vectors_per_shell vectors keep a
 * random subset of them (chosen with the given seed, so that the result is reproducible).
 */
class WaveVectors {
public:
	WaveVectors(const Box &box, double q_max, std::size_t max_vectors_per_shell = 20, double shell_width = 0.01, double q_min = 0., uint64_t seed = 42);

	/// All the vectors, shell after shell
	const std::vector<vec3> &vectors() const {
		return _vectors;
	}

	/// Shell k contains vectors[shell_offsets[k]:shell_offsets[k + 1]]
	const std::vector<std::size_t> &shell_offsets() const {
		return _offsets;
	}

	/// The mean modulus of the vectors of each shell
	const std::vector<double> &shell_q() const {
		return _shell_q;
	}

	std::size_t n_shells() const {
		return _shell_q.size();
	}

	std::size_t n_vectors() const {
		return _vectors.size();
	}

	/// The number of vectors of each shell
	std::vector<std::size_t> shell_sizes() const;

	/// The average, over the vectors of each shell, of a per-vector quantity
	std::vector<double> average_over_shells(const std::vector<double> &per_vector) const;

	const Box &box() const {
		return _box;
	}

private:
	Box _box;
	std::vector<vec3> _vectors;
	std::vector<std::size_t> _offsets;
	std::vector<double> _shell_q;
};

/**
 * @brief The density modes rho(q) = sum_j w_j exp(i q . r_j) of the given wave vectors.
 *
 * The sum runs over the selected particles (all of them if selection is nullptr). Weights are per particle (indexed by
 * row); if weights is nullptr, all weights are 1.
 */
std::vector<std::complex<double>> density_modes(const Frame &frame, const std::vector<vec3> &q_vectors, const std::vector<double> *weights = nullptr,
		const Selection *selection = nullptr);

} /* namespace ba */

#endif /* BAGGIANALYSIS_KERNELS_RECIPROCAL_H_ */
