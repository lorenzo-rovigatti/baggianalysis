/*
 * pairs.h
 *
 * Kernels that work on pairs of particles: neighbour lists and pair-distance histograms.
 */

#ifndef BAGGIANALYSIS_KERNELS_PAIRS_H_
#define BAGGIANALYSIS_KERNELS_PAIRS_H_

#include "../data/Frame.h"
#include "../data/Selection.h"

#include <array>
#include <vector>

namespace ba {

/// All the pairs of particles closer than a cutoff
struct NeighbourList {
	/// Pairs (i, j), with i < j, sorted
	std::vector<std::array<int64_t, 2>> pairs;
	/// The distance of each pair
	std::vector<double> distances;
	/// r_j - r_i for each pair (minimum image)
	std::vector<vec3> vectors;

	std::size_t size() const {
		return pairs.size();
	}
};

/**
 * @brief All the pairs of particles closer than cutoff (which cannot exceed half the smallest box side).
 *
 * If a selection is given, only pairs of selected particles are considered. Indices always refer to the frame's rows.
 */
NeighbourList neighbour_list(const Frame &frame, double cutoff, const Selection *selection = nullptr);

/// The histogram of the distances between pairs of particles
struct PairHistogram {
	/// The number of pairs in each bin
	std::vector<uint64_t> counts;
	/// The bin edges (n_bins + 1 values, from 0 to r_max)
	std::vector<double> edges;
	/// The total number of pairs that were considered (at any distance)
	double n_pairs = 0.;
};

/**
 * @brief The histogram of pair distances up to r_max (which cannot exceed half the smallest box side).
 *
 * Without selections, every unordered pair of particles is counted once. With selections a and b, an unordered pair
 * {i, j} is counted (once) if one particle is in a and the other in b. If only a is given, b is taken equal to a.
 */
PairHistogram pair_distance_histogram(const Frame &frame, double r_max, std::size_t n_bins, const Selection *a = nullptr, const Selection *b = nullptr);

} /* namespace ba */

#endif /* BAGGIANALYSIS_KERNELS_PAIRS_H_ */
