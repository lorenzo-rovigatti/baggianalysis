/*
 * bind_box.cpp
 */

#include "numpy_utils.h"

#include <baggianalysis/data/Box.h>

#include <nanobind/operators.h>
#include <nanobind/stl/string.h>

#include <spdlog/fmt/fmt.h>

using namespace nb::literals;

namespace ba::python {

namespace {

/// Apply f to every 3-vector of an array of shape (..., 3) and return a new array of the same shape
template<typename F>
nb::object apply_to_vectors(nb::handle input, F f) {
	nb::object array = as_contiguous(input, "float64");
	auto shape = array_shape(array);
	if(shape.empty() || shape.back() != 3) {
		throw nb::value_error("Expected an array whose last dimension has size 3");
	}

	nb::object result = nb::module_::import_("numpy").attr("empty_like")(array);
	auto in = nb::cast<nb::ndarray<const double, nb::c_contig, nb::device::cpu>>(array);
	auto out = nb::cast<nb::ndarray<double, nb::c_contig, nb::device::cpu>>(result);
	std::size_t n_vectors = in.size() / 3;
	const vec3 *in_data = reinterpret_cast<const vec3 *>(in.data());
	vec3 *out_data = reinterpret_cast<vec3 *>(out.data());
	for(std::size_t i = 0; i < n_vectors; i++) {
		out_data[i] = f(in_data[i]);
	}
	return result;
}

} // namespace

void bind_box(nb::module_ &m) {
	nb::class_<Box>(m, "Box", R"doc(
The simulation box.

Only orthorhombic boxes are supported for now. Boxes are immutable: build a new one to change it.
)doc")
		.def(nb::init<>(), "An unset box (all edges have zero length).")
		.def("__init__", [](Box *box, nb::handle matrix, const vec3 &origin) {
				nb::object array = as_contiguous(matrix, "float64");
				if(array_shape(array) != std::vector<std::size_t> { 3, 3 }) {
					throw nb::value_error("The box matrix must be a 3x3 array");
				}
				auto data = nb::cast<nb::ndarray<const double, nb::c_contig, nb::device::cpu>>(array).data();
				mat3 h;
				for(int row = 0; row < 3; row++) {
					for(int col = 0; col < 3; col++) {
						h[col][row] = data[3 * row + col];
					}
				}
				new (box) Box(h, origin);
			}, "matrix"_a, "origin"_a = vec3(0.), R"doc(
Build a box from its matrix, whose columns are the box edge vectors, and its origin (the corner with the smallest
coordinates). Only diagonal matrices are supported for now.
)doc")
		.def_static("orthorhombic", &Box::orthorhombic, "lengths"_a, "origin"_a = vec3(0.), R"doc(
Build an orthorhombic box with the given edge lengths, whose corner with the smallest coordinates is at ``origin``.
)doc")
		.def_prop_ro("is_set", &Box::is_set, "True if the box has been set (its edges have non-zero length).")
		.def_prop_ro("is_orthorhombic", &Box::is_orthorhombic)
		.def_prop_ro("lengths", &Box::lengths, "The edge lengths.")
		.def_prop_ro("origin", &Box::origin, "The corner with the smallest coordinates.")
		.def_prop_ro("matrix", [](const Box &box) {
				const mat3 &h = box.matrix();
				auto *data = new double[9];
				for(int row = 0; row < 3; row++) {
					for(int col = 0; col < 3; col++) {
						data[3 * row + col] = h[col][row];
					}
				}
				nb::capsule owner(data, [](void *p) noexcept {
					delete[] static_cast<double *>(p);
				});
				return nb::ndarray<nb::numpy, double, nb::shape<3, 3>>(data, { 3, 3 }, owner);
			}, nb::rv_policy::automatic, "The box matrix, whose columns are the edge vectors (a new array).")
		.def_prop_ro("volume", &Box::volume)
		.def("minimum_image", [](const Box &box, nb::handle deltas) {
				return apply_to_vectors(deltas, [&box](const vec3 &d) { return box.minimum_image(d); });
			}, "deltas"_a, R"doc(
The periodic images of the given distance vectors that have the smallest length.

Parameters
----------
deltas : array_like
    A single vector (shape ``(3,)``) or an array of vectors (shape ``(..., 3)``).
)doc")
		.def("wrap", [](const Box &box, nb::handle positions) {
				return apply_to_vectors(positions, [&box](const vec3 &p) { return box.wrap(p); });
			}, "positions"_a, R"doc(
The periodic images of the given positions that lie inside the box (between ``origin`` and ``origin + lengths``).

Parameters
----------
positions : array_like
    A single position (shape ``(3,)``) or an array of positions (shape ``(..., 3)``).
)doc")
		.def(nb::self == nb::self)
		.def(nb::self != nb::self)
		.def("__repr__", [](const Box &box) {
				if(!box.is_set()) {
					return std::string("Box()");
				}
				const vec3 &l = box.lengths();
				const vec3 &o = box.origin();
				return fmt::format("Box.orthorhombic(lengths=[{}, {}, {}], origin=[{}, {}, {}])", l.x, l.y, l.z, o.x, o.y, o.z);
			});
}

} // namespace ba::python
