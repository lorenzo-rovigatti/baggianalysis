#include <doctest/doctest.h>

#include <baggianalysis/data/Box.h>

using ba::Box;
using ba::vec3;

TEST_CASE("Box: a default box is unset") {
	Box box;
	CHECK_FALSE(box.is_set());
	CHECK(box.volume() == 0.);
}

TEST_CASE("Box: orthorhombic boxes") {
	Box box = Box::orthorhombic(vec3(2., 3., 4.), vec3(-1., 0., 0.));
	CHECK(box.is_set());
	CHECK(box.is_orthorhombic());
	CHECK(box.lengths() == vec3(2., 3., 4.));
	CHECK(box.origin() == vec3(-1., 0., 0.));
	CHECK(box.volume() == doctest::Approx(24.));
	CHECK(box.matrix()[1][1] == 3.);
	CHECK(box.matrix()[0][1] == 0.);
}

TEST_CASE("Box: invalid boxes are rejected") {
	CHECK_THROWS_AS(Box::orthorhombic(vec3(1., 0., 1.)), std::invalid_argument);
	CHECK_THROWS_AS(Box::orthorhombic(vec3(1., -2., 1.)), std::invalid_argument);

	ba::mat3 sheared(1.);
	sheared[1][0] = 0.5;
	CHECK_THROWS_AS(Box { sheared }, std::invalid_argument);
}

TEST_CASE("Box: minimum image") {
	Box box = Box::orthorhombic(vec3(10., 10., 10.));
	vec3 d = box.minimum_image(vec3(9., -6., 4.));
	CHECK(d.x == doctest::Approx(-1.));
	CHECK(d.y == doctest::Approx(4.));
	CHECK(d.z == doctest::Approx(4.));
}

TEST_CASE("Box: wrap respects the origin") {
	Box box = Box::orthorhombic(vec3(10., 10., 10.));
	vec3 w = box.wrap(vec3(12., -1., 5.));
	CHECK(w.x == doctest::Approx(2.));
	CHECK(w.y == doctest::Approx(9.));
	CHECK(w.z == doctest::Approx(5.));

	Box centred = Box::orthorhombic(vec3(10., 10., 10.), vec3(-5., -5., -5.));
	vec3 wc = centred.wrap(vec3(6., -6., 0.));
	CHECK(wc.x == doctest::Approx(-4.));
	CHECK(wc.y == doctest::Approx(4.));
	CHECK(wc.z == doctest::Approx(0.));
}

TEST_CASE("Box: equality") {
	CHECK(Box::orthorhombic(vec3(1., 2., 3.)) == Box::orthorhombic(vec3(1., 2., 3.)));
	CHECK(Box::orthorhombic(vec3(1., 2., 3.)) != Box::orthorhombic(vec3(1., 2., 3.), vec3(1., 0., 0.)));
}
