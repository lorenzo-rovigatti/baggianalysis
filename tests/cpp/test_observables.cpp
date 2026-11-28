#include "helpers.h"

#include <doctest/doctest.h>

#include <baggianalysis/observables/RDF.h>
#include <baggianalysis/observables/StructureFactor.h>

#include <algorithm>
#include <cmath>

using namespace ba;

TEST_CASE("RDF: an ideal gas has g(r) = 1") {
	RDF rdf(0.25);
	for(uint64_t seed = 0; seed < 10; seed++) {
		rdf.add(*test::random_frame(2000, 10., seed));
	}
	CHECK(rdf.n_frames() == 10);
	CHECK(rdf.r_max() == doctest::Approx(5.));
	CHECK(rdf.bin_size() == doctest::Approx(0.25));

	auto result = rdf.result();
	REQUIRE(result.r.size() == 20);
	CHECK(result.r.front() == doctest::Approx(0.125));
	// skip the first bins, whose few counts make them noisy
	for(std::size_t k = 4; k < result.g.size(); k++) {
		CHECK(result.g[k] == doctest::Approx(1.).epsilon(0.05));
	}

	rdf.reset();
	CHECK(rdf.n_frames() == 0);
	CHECK(rdf.result().g.empty());
}

TEST_CASE("RDF: in a cubic lattice nothing is closer than the lattice spacing") {
	RDF rdf(0.1, 1.5);
	rdf.add(*test::cubic_lattice(8, 1.));
	auto result = rdf.result();
	std::size_t first = std::find_if(result.g.begin(), result.g.end(), [](double g) { return g > 0.; }) - result.g.begin();
	REQUIRE(first < result.g.size());
	CHECK(result.r[first] == doctest::Approx(1.05));
	// 6 neighbours at distance 1: g = (N * 6 / 2 pairs) * V / (N (N - 1) / 2) / shell volume
	double N = 512., V = 512.;
	double expected = 6. * N / 2. * V / (N * (N - 1.) / 2.) / (4. / 3. * PI * (std::pow(1.1, 3) - 1.));
	CHECK(result.g[first] == doctest::Approx(expected));
}

TEST_CASE("RDF: invalid input") {
	CHECK_THROWS_AS(RDF(0.), std::invalid_argument);
	CHECK_THROWS_AS(RDF(0.1, -1.), std::invalid_argument);
	CHECK_THROWS_AS(RDF(0.1, 0., {}, { "A" }), std::invalid_argument);

	RDF too_long(0.1, 6.);
	CHECK_THROWS_AS(too_long.add(*test::random_frame(10, 10.)), std::invalid_argument);

	RDF unknown_type(0.1, 0., { "A" });
	CHECK_THROWS_AS(unknown_type.add(*test::random_frame(10, 10.)), std::out_of_range);
}

TEST_CASE("StructureFactor: Bragg peaks of a cubic lattice") {
	int n = 6;
	double a = 1.;
	double N = n * n * n;
	auto lattice = test::cubic_lattice(n, a);

	// per vector: |rho(q)|^2 / N is N for reciprocal lattice vectors and 0 otherwise
	WaveVectors vectors(lattice->box(), 2. * PI / a + 0.1, 1000, 0.001);
	auto modes = density_modes(*lattice, vectors.vectors());
	double dq = 2. * PI / (n * a);
	std::vector<double> bragg(vectors.n_vectors(), 0.);
	for(std::size_t m = 0; m < modes.size(); m++) {
		const vec3 &q = vectors.vectors()[m];
		bool is_bragg = true;
		for(int d = 0; d < 3; d++) {
			is_bragg = is_bragg && std::lround(q[d] / dq) % n == 0;
		}
		bragg[m] = is_bragg ? 1. : 0.;
		CHECK(std::norm(modes[m]) / N == doctest::Approx(is_bragg ? N : 0.).epsilon(1e-9).scale(N));
	}

	// per shell: S(q) is N times the fraction of Bragg vectors in the shell
	StructureFactor sq(2. * PI / a + 0.1, 1000, 0.001);
	sq.add(*lattice);
	auto result = sq.result();
	auto fractions = vectors.average_over_shells(bragg);
	REQUIRE(result.S.size() == fractions.size());
	for(std::size_t k = 0; k < result.S.size(); k++) {
		CHECK(result.S[k] == doctest::Approx(N * fractions[k]).epsilon(1e-9).scale(N));
	}
	// the shell at |q| = 2 pi / a contains the 3 axis vectors and the 12 (4, 4, 2)-like ones
	std::size_t shell = std::min_element(result.q.begin(), result.q.end(), [a](double x, double y) {
		return std::abs(x - 2. * PI / a) < std::abs(y - 2. * PI / a);
	}) - result.q.begin();
	CHECK(result.q[shell] == doctest::Approx(2. * PI / a));
	CHECK(result.S[shell] == doctest::Approx(3. * N / 15.));
	CHECK(result.n_frames.front() == 1);
}

TEST_CASE("StructureFactor: an ideal gas has S(q) = 1") {
	StructureFactor sq(5., 50, 0.01);
	for(uint64_t seed = 0; seed < 20; seed++) {
		sq.add(*test::random_frame(500, 10., seed));
	}
	auto result = sq.result();
	double mean = 0.;
	for(auto s : result.S) {
		mean += s;
	}
	mean /= result.S.size();
	CHECK(mean == doctest::Approx(1.).epsilon(0.05));
}

TEST_CASE("StructureFactor: types and weights") {
	auto frame = test::random_frame(100, 8., 5);
	frame->add_property("weights", DType::FLOAT64);
	for(std::size_t i = 0; i < 10; i++) {
		frame->values<double>("weights")[i] = 1.;
	}

	// with weights equal to 0 or 1, the weighted S(q) is the S(q) of the weighted particles, times N_w / N
	StructureFactor weighted(4., 20, 0.01, 0., {}, "weights");
	weighted.add(*frame);
	auto subset = frame->subset({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 });
	StructureFactor plain(4., 20, 0.01);
	plain.add(*subset);

	auto w = weighted.result();
	auto p = plain.result();
	REQUIRE(w.S.size() == p.S.size());
	for(std::size_t k = 0; k < w.S.size(); k++) {
		CHECK(w.S[k] == doctest::Approx(p.S[k] * 10. / 100.));
	}

	StructureFactor bad_weights(4., 20, 0.01, 0., {}, "positions");
	CHECK_THROWS_AS(bad_weights.add(*frame), std::invalid_argument);
}
