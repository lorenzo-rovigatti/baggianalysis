/*
 * pairs.cpp
 */

#include <baggianalysis/kernels/CellList.h>
#include <baggianalysis/kernels/pairs.h>

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace ba {

NeighbourList neighbour_list(const Frame &frame, double cutoff, const Selection *selection) {
	if(selection != nullptr) {
		check_selection(*selection, frame.N());
	}
	CellList cells(frame.box(), frame.positions(), cutoff, selection);

	struct Entry {
		std::array<int64_t, 2> pair;
		double distance;
		vec3 vector;
	};
	std::vector<Entry> entries;
	cells.for_each_pair([&entries](int64_t i, int64_t j, const vec3 &delta, double r2) {
		entries.push_back({ { i, j }, std::sqrt(r2), delta });
	});
	std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
		return a.pair < b.pair;
	});

	NeighbourList list;
	list.pairs.reserve(entries.size());
	list.distances.reserve(entries.size());
	list.vectors.reserve(entries.size());
	for(const auto &entry : entries) {
		list.pairs.push_back(entry.pair);
		list.distances.push_back(entry.distance);
		list.vectors.push_back(entry.vector);
	}
	return list;
}

PairHistogram pair_distance_histogram(const Frame &frame, double r_max, std::size_t n_bins, const Selection *a, const Selection *b) {
	if(n_bins == 0) {
		throw std::invalid_argument("The histogram needs at least one bin");
	}
	if(a == nullptr && b != nullptr) {
		std::swap(a, b);
	}

	std::size_t N = frame.N();
	PairHistogram histogram;
	histogram.counts.assign(n_bins, 0);
	histogram.edges.resize(n_bins + 1);
	double bin_size = r_max / n_bins;
	for(std::size_t k = 0; k <= n_bins; k++) {
		histogram.edges[k] = k * bin_size;
	}

	auto add = [&histogram, bin_size, n_bins](double r2) {
		std::size_t bin = static_cast<std::size_t>(std::sqrt(r2) / bin_size);
		histogram.counts[std::min(bin, n_bins - 1)]++;
	};

	if(a == nullptr) {
		CellList cells(frame.box(), frame.positions(), r_max);
		cells.for_each_pair([&add](int64_t, int64_t, const vec3 &, double r2) {
			add(r2);
		});
		histogram.n_pairs = 0.5 * N * (N - 1.);
		return histogram;
	}

	if(b == nullptr) {
		b = a;
	}
	auto in_a = selection_mask(*a, N);
	auto in_b = selection_mask(*b, N);

	// the cell list only needs the particles that are in a or in b
	Selection either;
	std::size_t n_both = 0;
	for(std::size_t i = 0; i < N; i++) {
		if(in_a[i] || in_b[i]) {
			either.push_back(i);
		}
		if(in_a[i] && in_b[i]) {
			n_both++;
		}
	}

	CellList cells(frame.box(), frame.positions(), r_max, &either);
	cells.for_each_pair([&add, &in_a, &in_b](int64_t i, int64_t j, const vec3 &, double r2) {
		if((in_a[i] && in_b[j]) || (in_a[j] && in_b[i])) {
			add(r2);
		}
	});

	// ordered pairs (i in a, j in b, i != j), minus the unordered pairs that were counted twice (both particles in a and b)
	double n_a = a->size();
	double n_b = b->size();
	histogram.n_pairs = n_a * n_b - n_both - 0.5 * n_both * (n_both - 1.);
	return histogram;
}

} /* namespace ba */
