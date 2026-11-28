#include <doctest/doctest.h>

#include <baggianalysis/data/Builder.h>
#include <baggianalysis/data/Topology.h>

using namespace ba;

TEST_CASE("Topology: default link types") {
	Bonds bonds;
	bonds.particles = { {0, 1}, {1, 2} };
	Topology topology(3, bonds);
	CHECK(topology.bonds().types == std::vector<int32_t> { 0, 0 });
	CHECK(topology.bonds().type_map.names() == std::vector<std::string> { Bonds::DEFAULT_TYPE });
	CHECK(topology.angles().empty());
}

TEST_CASE("Topology: validation") {
	Bonds out_of_range;
	out_of_range.particles = { {0, 3} };
	CHECK_THROWS_AS(Topology(3, out_of_range), std::invalid_argument);

	Bonds wrong_types;
	wrong_types.particles = { {0, 1} };
	wrong_types.types = { 0, 0 };
	CHECK_THROWS_AS(Topology(3, wrong_types), std::invalid_argument);

	Bonds unknown_type;
	unknown_type.add({0, 1}, "A");
	unknown_type.types[0] = 1;
	CHECK_THROWS_AS(Topology(3, unknown_type), std::invalid_argument);
}

TEST_CASE("Topology: molecules are connected components of the bond graph") {
	Bonds bonds;
	bonds.add({4, 2});
	bonds.add({2, 5});
	bonds.add({1, 3});
	bonds.add({3, 3}); // self-bonds are allowed
	bonds.add({1, 3}); // and so are duplicates
	Topology topology(6, bonds);

	CHECK(topology.n_molecules() == 3);
	CHECK(topology.molecule_ids() == std::vector<int64_t> { 0, 1, 2, 1, 2, 2 });
}

TEST_CASE("Builder: build a system from scratch") {
	Builder builder(Box::orthorhombic(vec3(10.)));
	auto a = builder.add_particle("A", vec3(1., 0., 0.));
	auto b = builder.add_particle("B", vec3(2., 0., 0.), 10);
	auto c = builder.add_particle("A", vec3(3., 0., 0.));
	builder.add_bond(a, b);
	builder.add_angle(a, b, c, "bent");
	builder.set_step(5);

	CHECK_THROWS_AS(builder.add_particle("A", vec3(0.), 10), std::invalid_argument);
	CHECK_THROWS_AS(builder.add_bond(a, 3), std::out_of_range);

	auto frame = builder.build();
	CHECK(frame->N() == 3);
	CHECK(frame->ids()[2] == 11);
	CHECK(frame->types()[1] == frame->type_id("B"));
	CHECK(frame->types()[2] == frame->type_id("A"));
	CHECK(frame->positions()[2] == vec3(3., 0., 0.));
	CHECK(frame->box() == Box::orthorhombic(vec3(10.)));
	CHECK(frame->step() == 5);
	REQUIRE(frame->topology() != nullptr);
	CHECK(frame->topology()->bonds().size() == 1);
	CHECK(frame->topology()->angles().type_map.names() == std::vector<std::string> { "bent" });
	CHECK(frame->topology()->n_molecules() == 2);
}

TEST_CASE("Builder: an empty builder builds an empty frame") {
	auto frame = Builder().build();
	CHECK(frame->N() == 0);
	CHECK(frame->type_map()->size() == 1);
}

TEST_CASE("Builder: round trip through a frame, removing particles") {
	Builder original;
	for(int i = 0; i < 5; i++) {
		original.add_particle(i % 2 ? "B" : "A", vec3(i, 0., 0.));
	}
	original.add_bond(0, 1);
	original.add_bond(1, 2);
	original.add_bond(3, 4, "other");
	original.add_angle(0, 1, 2);
	auto frame = original.build();
	frame->add_property("charges");
	frame->values<double>("charges")[3] = -1.;

	Builder builder = Builder::from_frame(*frame);
	CHECK(builder.N() == 5);
	builder.remove_particles({ 2, 0 });
	auto edited = builder.build();

	CHECK(edited->N() == 3);
	CHECK(edited->ids()[0] == 1);
	CHECK(edited->ids()[2] == 4);
	CHECK(edited->positions()[1] == vec3(3., 0., 0.));
	CHECK(edited->values<double>("charges")[1] == -1.);

	// only the 3-4 bond survives, and it now links rows 1 and 2
	const auto &bonds = edited->topology()->bonds();
	REQUIRE(bonds.size() == 1);
	CHECK(bonds.particles[0] == std::array<int64_t, 2> { 1, 2 });
	CHECK(bonds.type_map.name(bonds.types[0]) == "other");
	CHECK(edited->topology()->angles().empty());

	// the original frame is untouched
	CHECK(frame->N() == 5);
	CHECK(frame->topology()->bonds().size() == 3);

	// new ids continue from the largest one in use
	CHECK(builder.add_particle("C", vec3(0.)) == 3);
	CHECK(builder.build()->ids()[3] == 5);
	CHECK_FALSE(frame->type_map()->contains("C"));
}
