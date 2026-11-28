#include <doctest/doctest.h>

#include <baggianalysis/data/Frame.h>
#include <baggianalysis/data/Topology.h>

using namespace ba;

TEST_CASE("TypeMap: ids are positions, and the map is append-only") {
	TypeMap map({"A", "B"});
	CHECK(map.size() == 2);
	CHECK(map.id("B") == 1);
	CHECK(map.name(0) == "A");
	CHECK(map.add("B") == 1);
	CHECK(map.add("C") == 2);
	CHECK(map.contains("C"));
	CHECK_THROWS_AS(map.id("D"), std::out_of_range);
	CHECK_THROWS_AS(map.name(3), std::out_of_range);
	CHECK_THROWS_AS(TypeMap({"A", "A"}), std::invalid_argument);
}

TEST_CASE("Property: layout and dtype checks") {
	auto p = Property::make<double>(4, {3, 3});
	CHECK(p->rows() == 4);
	CHECK(p->row_size() == 9);
	CHECK(p->size() == 36);
	CHECK(p->shape() == std::vector<std::size_t> { 4, 3, 3 });
	CHECK(p->data<double>()[35] == 0.);
	CHECK_THROWS_AS(p->data<int64_t>(), std::invalid_argument);

	auto copy = p->clone();
	copy->data<double>()[0] = 1.;
	CHECK(p->data<double>()[0] == 0.);
}

TEST_CASE("Frame: a new frame has positions, ids and types") {
	Frame frame(3);
	CHECK(frame.N() == 3);
	CHECK(frame.property_names() == std::vector<std::string> { "ids", "positions", "types" });
	CHECK(frame.ids()[2] == 2);
	CHECK(frame.types()[1] == 0);
	CHECK(frame.type_map()->names() == std::vector<std::string> { Frame::DEFAULT_TYPE });
	CHECK(frame.positions()[1] == vec3(0.));
	CHECK_FALSE(frame.step().has_value());
	CHECK(frame.topology() == nullptr);
}

TEST_CASE("Frame: positions are views of the property buffer") {
	Frame frame(2);
	frame.positions()[1] = vec3(1., 2., 3.);
	const double *raw = frame.property("positions")->data<double>();
	CHECK(raw[3] == 1.);
	CHECK(raw[5] == 3.);
}

TEST_CASE("Frame: properties") {
	Frame frame(2);

	SUBCASE("reserved properties have a fixed layout") {
		auto v = frame.add_property("velocities");
		CHECK(v->row_shape() == std::vector<std::size_t> { 3 });
		frame.vectors("velocities")[0] = vec3(1., 0., 0.);
		CHECK(frame.values<double>("velocities")[0] == 1.);

		CHECK_THROWS_AS(frame.add_property("masses", DType::INT64), std::invalid_argument);
		CHECK_THROWS_AS(frame.set_property("orientations", Property::make<double>(2, {3})), std::invalid_argument);
		CHECK_THROWS_AS(frame.add_property("not_reserved"), std::invalid_argument);
	}

	SUBCASE("custom properties") {
		frame.add_property("cluster", DType::INT32);
		frame.values<int32_t>("cluster")[1] = 7;
		CHECK(frame.has("cluster"));
		CHECK_THROWS_AS(frame.add_property("cluster", DType::INT32), std::invalid_argument);
		CHECK_THROWS_AS(frame.vectors("cluster"), std::invalid_argument);

		auto replacement = Property::make<double>(2, {4});
		frame.set_property("cluster", replacement);
		CHECK(frame.property("cluster") == replacement);

		frame.remove_property("cluster");
		CHECK_FALSE(frame.has("cluster"));
		CHECK_THROWS_AS(frame.property("cluster"), std::out_of_range);
	}

	SUBCASE("properties must have N rows") {
		CHECK_THROWS_AS(frame.set_property("x", Property::make<double>(3)), std::invalid_argument);
	}

	SUBCASE("mandatory properties cannot be removed") {
		CHECK_THROWS_AS(frame.remove_property("positions"), std::invalid_argument);
		CHECK_THROWS_AS(frame.remove_property("ids"), std::invalid_argument);
		CHECK_THROWS_AS(frame.remove_property("types"), std::invalid_argument);
	}
}

TEST_CASE("Frame: properties outlive the frame") {
	std::shared_ptr<Property> positions;
	{
		Frame frame(2);
		frame.positions()[0] = vec3(4., 5., 6.);
		positions = frame.property("positions");
	}
	CHECK(positions->data<double>()[2] == 6.);
}

TEST_CASE("Frame: type map") {
	Frame frame(2, std::make_shared<TypeMap>(std::vector<std::string> { "A", "B" }));
	frame.types()[1] = frame.type_id("B");
	CHECK(frame.types()[1] == 1);
	CHECK_THROWS_AS(frame.set_type_map(std::make_shared<TypeMap>(std::vector<std::string> { "A" })), std::invalid_argument);
	CHECK_THROWS_AS(frame.set_type_map(nullptr), std::invalid_argument);
}

TEST_CASE("Frame: copies are deep, but share the type map and the topology") {
	Frame frame(2);
	frame.set_time(1.5);
	frame.set_step(100);
	frame.attributes()["energy"] = -1.;
	frame.set_topology(std::make_shared<Topology>(2));

	auto copy = frame.copy();
	copy->positions()[0] = vec3(1.);
	copy->attributes()["energy"] = -2.;

	CHECK(frame.positions()[0] == vec3(0.));
	CHECK(std::get<double>(frame.attributes()["energy"]) == -1.);
	CHECK(copy->time() == 1.5);
	CHECK(copy->step() == 100);
	CHECK(copy->type_map() == frame.type_map());
	CHECK(copy->topology() == frame.topology());
}

TEST_CASE("Frame: the topology must match the number of particles") {
	Frame frame(2);
	CHECK_THROWS_AS(frame.set_topology(std::make_shared<Topology>(3)), std::invalid_argument);
	frame.set_topology(std::make_shared<Topology>(2));
	frame.set_topology(nullptr);
	CHECK(frame.topology() == nullptr);
}
