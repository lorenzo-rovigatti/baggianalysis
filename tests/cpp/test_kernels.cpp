#include "helpers.h"

#include <doctest/doctest.h>

#include <baggianalysis/data/Builder.h>
#include <baggianalysis/data/Selection.h>
#include <baggianalysis/kernels/CellList.h>
#include <baggianalysis/kernels/pairs.h>
#include <baggianalysis/kernels/reciprocal.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <set>

using namespace ba;

namespace {

/// All pairs closer than cutoff, by brute force
std::set<std::array<int64_t, 2>> brute_force_pairs(const Frame &frame, double cutoff) {
	std::set<std::array<int64_t, 2>> pairs;
	auto positions = frame.positions();
	for(std::size_t i = 0; i < frame.N(); i++) {
		for(std::size_t j = i + 1; j < frame.N(); j++) {
			vec3 d = frame.box().minimum_image(positions[j] - positions[i]);
			if(glm::dot(d, d) < cutoff * cutoff) {
				pairs.insert({ static_cast<int64_t>(i), static_cast<int64_t>(j) });
			}
		}
	}
	return pairs;
}

} // namespace

TEST_CASE("Selections") {
	Builder builder;
	builder.add_particle("A", vec3(0.));
	builder.add_particle("B", vec3(1.));
	builder.add_particle("A", vec3(2.));
	builder.add_particle("C", vec3(3.));
	builder.add_bond(0, 1);
	builder.add_bond(2, 3);
	auto frame = builder.build();

	CHECK(select_all(*frame) == Selection { 0, 1, 2, 3 });
	CHECK(select_types(*frame, { "A", "C" }) == Selection { 0, 2, 3 });
	CHECK_THROWS_AS(select_types(*frame, { "D" }), std::out_of_range);
	CHECK_THROWS_AS(check_selection({ 0, 0 }, 4), std::invalid_argument);
	CHECK_THROWS_AS(check_selection({ 4 }, 4), std::out_of_range);

	auto subset = frame->subset({ 3, 2, 0 });
	CHECK(subset->N() == 3);
	CHECK(subset->positions()[0] == vec3(3.));
	CHECK(subset->ids()[2] == 0);
	CHECK(subset->type_map() == frame->type_map());
	// only the 2-3 bond survives, as 1-0 in the new numbering
	REQUIRE(subset->topology()->bonds().size() == 1);
	CHECK(subset->topology()->bonds().particles[0] == std::array<int64_t, 2> { 1, 0 });
	CHECK_THROWS_AS(frame->subset({ 1, 1 }), std::invalid_argument);
}

TEST_CASE("CellList: same pairs as brute force") {
	auto frame = test::random_frame(500, 10.);

	for(double cutoff : { 1.2, 3.0, 5.0 }) {
		CellList cells(frame->box(), frame->positions(), cutoff);
		CHECK(cells.uses_cells() == (cutoff < 10. / 3.));

		std::set<std::array<int64_t, 2>> found;
		std::size_t calls = 0;
		cells.for_each_pair([&](int64_t i, int64_t j, const vec3 &delta, double r2) {
			CHECK(i < j);
			CHECK(r2 == doctest::Approx(glm::dot(delta, delta)));
			found.insert({ i, j });
			calls++;
		});
		CHECK(calls == found.size()); // no pair is visited twice
		CHECK(found == brute_force_pairs(*frame, cutoff));
	}

	CHECK_THROWS_AS(CellList(frame->box(), frame->positions(), 5.1), std::invalid_argument);
	CHECK_THROWS_AS(CellList(Box(), frame->positions(), 1.), std::invalid_argument);
}

TEST_CASE("neighbour_list") {
	auto frame = test::random_frame(300, 8., 7);
	auto list = neighbour_list(*frame, 1.5);
	auto expected = brute_force_pairs(*frame, 1.5);
	REQUIRE(list.size() == expected.size());
	CHECK(std::set<std::array<int64_t, 2>>(list.pairs.begin(), list.pairs.end()) == expected);
	CHECK(std::is_sorted(list.pairs.begin(), list.pairs.end()));
	for(std::size_t k = 0; k < list.size(); k++) {
		CHECK(list.distances[k] == doctest::Approx(glm::length(list.vectors[k])));
	}

	Selection selection { 0, 5, 10, 20, 50, 100 };
	for(const auto &pair : neighbour_list(*frame, 3., &selection).pairs) {
		CHECK(std::count(selection.begin(), selection.end(), pair[0]) == 1);
		CHECK(std::count(selection.begin(), selection.end(), pair[1]) == 1);
	}
}

TEST_CASE("pair_distance_histogram: counts and number of pairs") {
	auto frame = test::random_frame(200, 6., 3);
	auto histogram = pair_distance_histogram(*frame, 3., 30);
	CHECK(histogram.n_pairs == 200. * 199. / 2.);
	CHECK(histogram.edges.back() == doctest::Approx(3.));

	uint64_t total = 0;
	for(auto c : histogram.counts) {
		total += c;
	}
	CHECK(total == brute_force_pairs(*frame, 3.).size());

	// partial histograms: a pair counts if one particle is in a and the other in b
	Selection a { 0, 1, 2, 3, 4, 5 };
	Selection b { 4, 5, 6, 7 };
	auto partial = pair_distance_histogram(*frame, 3., 30, &a, &b);
	// ordered pairs: 6 * 4 - 2 (i == j); minus the pair {4, 5}, counted twice
	CHECK(partial.n_pairs == 21.);

	uint64_t expected = 0;
	for(const auto &pair : brute_force_pairs(*frame, 3.)) {
		auto in = [](const Selection &s, int64_t i) { return std::count(s.begin(), s.end(), i) > 0; };
		if((in(a, pair[0]) && in(b, pair[1])) || (in(a, pair[1]) && in(b, pair[0]))) {
			expected++;
		}
	}
	uint64_t partial_total = 0;
	for(auto c : partial.counts) {
		partial_total += c;
	}
	CHECK(partial_total == expected);

	// a single selection means a = b
	auto same = pair_distance_histogram(*frame, 3., 30, &a);
	CHECK(same.n_pairs == 15.);
}

TEST_CASE("WaveVectors") {
	Box box = Box::orthorhombic(vec3(10., 12., 14.));
	WaveVectors all(box, 3., 1000000, 0.01);

	std::set<std::array<long, 3>> seen;
	vec3 dq = 2. * PI / box.lengths();
	for(const auto &q : all.vectors()) {
		CHECK(glm::length(q) <= 3. + 1e-12);
		std::array<long, 3> n { std::lround(q.x / dq.x), std::lround(q.y / dq.y), std::lround(q.z / dq.z) };
		std::array<long, 3> minus { -n[0], -n[1], -n[2] };
		CHECK(seen.count(minus) == 0); // q and -q are never both present
		CHECK(seen.insert(n).second);
	}
	// the smallest vector is 2 pi / Lz
	CHECK(all.shell_q().front() == doctest::Approx(dq.z));
	CHECK(std::is_sorted(all.shell_q().begin(), all.shell_q().end()));
	CHECK(all.shell_offsets().back() == all.n_vectors());

	// subsets are capped and reproducible
	WaveVectors capped(box, 3., 5, 0.01, 1.);
	for(auto size : capped.shell_sizes()) {
		CHECK(size <= 5);
	}
	CHECK(capped.shell_q().front() >= 1. - 0.01);
	CHECK(WaveVectors(box, 3., 5, 0.01, 1.).vectors() == capped.vectors());
	CHECK(WaveVectors(box, 3., 5, 0.01, 1., 7).vectors() != capped.vectors());

	std::vector<double> ones(all.n_vectors(), 1.);
	for(auto value : all.average_over_shells(ones)) {
		CHECK(value == 1.);
	}
}

TEST_CASE("density_modes") {
	auto frame = test::random_frame(50, 5., 11);
	std::vector<vec3> qs { vec3(1., 0., 0.), vec3(0.3, -2., 1.) };

	auto modes = density_modes(*frame, qs);
	auto positions = frame->positions();
	std::complex<double> expected = 0.;
	for(const auto &r : positions) {
		expected += std::exp(std::complex<double>(0., glm::dot(qs[1], r)));
	}
	CHECK(modes[1].real() == doctest::Approx(expected.real()));
	CHECK(modes[1].imag() == doctest::Approx(expected.imag()));

	// weights and selections
	std::vector<double> weights(50, 0.);
	weights[3] = 2.;
	Selection selection { 3 };
	auto weighted = density_modes(*frame, qs, &weights);
	auto selected = density_modes(*frame, qs, nullptr, &selection);
	CHECK(std::abs(weighted[0]) == doctest::Approx(2.));
	CHECK(std::abs(selected[0]) == doctest::Approx(1.));
	CHECK(std::arg(weighted[0]) == doctest::Approx(std::arg(selected[0])));
}
