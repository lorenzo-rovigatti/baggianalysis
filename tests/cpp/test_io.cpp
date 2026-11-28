#include "helpers.h"

#include <doctest/doctest.h>

#include <baggianalysis/io/OxDNAReader.h>
#include <baggianalysis/io/Trajectory.h>

#include <glm/geometric.hpp>

using namespace ba;
using test::TempFile;

namespace {

const char *TRAJECTORY = R"(t = 100
b = 10 10 10
E = -1.5 -2 0.5
1 2 3 1 0 0 0 0 1 0.1 0.2 0.3 0 0 1
4 5 6 0 1 0 1 0 0 0 0 0 0 0 0
-1 -2 -3 2 0 0 0 0 3 0 0 0 0 0 0
t = 200
b = 11 11 11
E = -1 -1.5 0.5
1.5 2 3 1 0 0 0 0 1 0 0 0 0 0 0
4 5 6 0 1 0 1 0 0 0 0 0 0 0 0

-1 -2 -3 1 0 0 0 0 1 0 0 0 0 0 0
t = 300
b = 12 12 12
E = 0 0 0
0 0 0
1 1 1
2 2 2
)";

} // namespace

TEST_CASE("OxDNAReader: index, headers and per-particle data") {
	TempFile file("trajectory.dat", TRAJECTORY);
	OxDNAReader reader({ file.path() }, "", "default", 0.005);

	REQUIRE(reader.n_frames() == 3);
	CHECK(reader.steps() == std::vector<std::optional<int64_t>> { 100, 200, 300 });
	CHECK(reader.times()[1] == doctest::Approx(1.));

	auto frame = reader.read_frame(0);
	CHECK(frame->N() == 3);
	CHECK(frame->step() == 100);
	CHECK(frame->time() == doctest::Approx(0.5));
	CHECK(frame->box() == Box::orthorhombic(vec3(10.)));
	CHECK(std::get<double>(frame->attributes().at("energy_potential")) == -2.);
	CHECK(frame->positions()[2] == vec3(-1., -2., -3.));
	CHECK(frame->vectors("velocities")[0] == vec3(0.1, 0.2, 0.3));
	CHECK(frame->vectors("angular_velocities")[0] == vec3(0., 0., 1.));
	CHECK(frame->type_map()->names() == std::vector<std::string> { "0" });
	CHECK(frame->topology() == nullptr);

	// orientations: a1, a2 = a3 x a1 and a3, normalised
	const mat3 *orientations = reinterpret_cast<const mat3 *>(frame->property("orientations")->data<double>());
	CHECK(orientations[1][0] == vec3(0., 1., 0.));
	CHECK(orientations[1][2] == vec3(1., 0., 0.));
	CHECK(orientations[1][1] == vec3(0., 0., 1.)); // a3 x a1 = x x y
	CHECK(orientations[2][0] == vec3(1., 0., 0.));
	CHECK(orientations[2][2] == vec3(0., 0., 1.));

	// frames are read independently, in any order
	auto last = reader.read_frame(2);
	CHECK(last->N() == 3);
	CHECK_FALSE(last->has("orientations"));
	CHECK_FALSE(last->has("velocities"));
	CHECK(reader.read_frame(1)->positions()[0].x == 1.5);
	CHECK_THROWS_AS(reader.read_frame(3), std::out_of_range);
}

TEST_CASE("OxDNAReader: several files, and non-integer times") {
	TempFile first("first.dat", "t = 0\nb = 5 5 5\nE = 0 0 0\n0 0 0\n");
	TempFile second("second.dat", "t = 1.5e3\nb = 5 5 5\nE = 0 0 0\n1 1 1\n");
	OxDNAReader reader({ first.path(), second.path() }, "", "default", 2.);
	REQUIRE(reader.n_frames() == 2);
	CHECK(reader.steps()[1] == std::nullopt);
	CHECK(reader.times()[1] == 1500.);
	CHECK(reader.read_frame(1)->positions()[0] == vec3(1.));
}

TEST_CASE("OxDNAReader: invalid files") {
	TempFile no_frames("no_frames.dat", "b = 1 1 1\n");
	CHECK_THROWS_AS(OxDNAReader({ no_frames.path() }), std::runtime_error);
	CHECK_THROWS_AS(OxDNAReader({ "/this/file/does/not/exist" }), std::runtime_error);

	TempFile columns("columns.dat", "t = 0\nb = 5 5 5\nE = 0 0 0\n0 0 0\n1 1 1 0 0 1 1 0 0\n");
	CHECK_THROWS_AS(OxDNAReader({ columns.path() }).read_frame(0), std::runtime_error);

	TempFile garbage("garbage.dat", "t = 0\nb = 5 5 5\nE = 0 0 0\n0 zero 0\n");
	CHECK_THROWS_AS(OxDNAReader({ garbage.path() }).read_frame(0), std::runtime_error);
}

TEST_CASE("oxDNA topologies") {
	TempFile configuration("conf.dat", "t = 0\nb = 5 5 5\nE = 0 0 0\n0 0 0\n1 0 0\n2 0 0\n3 0 0\n");

	SUBCASE("default") {
		TempFile topology("default.top", "4 1\n");
		OxDNAReader reader({ configuration.path() }, topology.path());
		auto frame = reader.read_frame(0);
		CHECK(frame->type_map()->names() == std::vector<std::string> { "0", "1" });
		CHECK(std::vector<int32_t>(frame->types().begin(), frame->types().end()) == std::vector<int32_t> { 0, 0, 0, 1 });
		REQUIRE(frame->topology() != nullptr);
		CHECK(frame->topology()->bonds().empty());
	}

	SUBCASE("dna") {
		TempFile topology("dna.top", "4 2\n1 A -1 1\n1 T 0 -1\n2 G -1 3\n2 C 2 -1\n");
		OxDNAReader reader({ configuration.path() }, topology.path(), "dna");
		auto frame = reader.read_frame(0);
		CHECK(frame->type_map()->names() == std::vector<std::string> { "A", "T", "G", "C" });
		const auto &bonds = frame->topology()->bonds();
		REQUIRE(bonds.size() == 2);
		CHECK(bonds.particles[0] == std::array<int64_t, 2> { 0, 1 });
		CHECK(bonds.particles[1] == std::array<int64_t, 2> { 2, 3 });
		CHECK(frame->topology()->n_molecules() == 2);
	}

	SUBCASE("detailed_polymer") {
		TempFile topology("polymer.top", "4 1\n0 0 A 1\n1\n1 0 B 2\n0 2\n2 0 A 1\n1\n3 0 C 0\n\n");
		OxDNAReader reader({ configuration.path() }, topology.path(), "detailed_polymer");
		auto frame = reader.read_frame(0);
		CHECK(frame->type_map()->names() == std::vector<std::string> { "A", "B", "C" });
		CHECK(frame->topology()->bonds().size() == 2);
		CHECK(frame->topology()->n_molecules() == 2);
	}

	SUBCASE("tsp") {
		TempFile topology("tsp.top", "1\n1 3 0.5\n");
		OxDNAReader reader({ configuration.path() }, topology.path(), "tsp");
		CHECK(reader.read_frame(0)->N() == 4);
	}

	SUBCASE("the number of particles must match") {
		TempFile topology("wrong.top", "5\n");
		OxDNAReader reader({ configuration.path() }, topology.path());
		CHECK_THROWS_AS(reader.read_frame(0), std::runtime_error);
	}

	SUBCASE("unknown format") {
		TempFile topology("default.top", "4\n");
		CHECK_THROWS_AS(OxDNAReader({ configuration.path() }, topology.path(), "nope"), std::invalid_argument);
	}
}

TEST_CASE("Trajectory: transforms and caching") {
	TempFile file("trajectory.dat", TRAJECTORY);
	Trajectory trajectory(std::make_shared<OxDNAReader>(std::vector<std::string> { file.path() }));
	REQUIRE(trajectory.size() == 3);

	// without caching, every access returns a new frame
	CHECK(trajectory.frame(0) != trajectory.frame(0));

	trajectory.add_transform([](std::shared_ptr<Frame> frame) {
		frame->positions()[0] += vec3(100.);
		return frame;
	});
	CHECK(trajectory.frame(0)->positions()[0].x == 101.);

	trajectory.load();
	CHECK(trajectory.is_loaded());
	auto cached = trajectory.frame(1);
	CHECK(trajectory.frame(1) == cached);
	cached->positions()[1] = vec3(0.);
	CHECK(trajectory.frame(1)->positions()[1] == vec3(0.));

	// adding a transform clears the cache
	trajectory.add_transform([](std::shared_ptr<Frame> frame) {
		return frame->subset({ 0 });
	});
	CHECK_FALSE(trajectory.is_loaded());
	CHECK(trajectory.frame(1)->N() == 1);
	CHECK(trajectory.frame(1)->positions()[0].x == 101.5);
	CHECK_THROWS_AS(trajectory.frame(3), std::out_of_range);
}
