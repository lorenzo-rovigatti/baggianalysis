/*
 * numpy_utils.cpp
 */

#include "numpy_utils.h"

#include <nanobind/stl/string.h>

#include <spdlog/fmt/fmt.h>

#include <cstring>

using namespace nb::literals;

namespace ba::python {

namespace {

template<typename T>
nb::object typed_view(const std::shared_ptr<Property> &property, nb::handle owner) {
	auto shape = property->shape();
	return nb::ndarray<nb::numpy, T>(property->data<T>(), shape.size(), shape.data(), owner).cast();
}

std::string shape_string(const std::vector<std::size_t> &shape) {
	// same format as numpy's shapes, without the parentheses
	return (shape.size() == 1) ? fmt::format("{},", shape[0]) : fmt::format("{}", fmt::join(shape.begin(), shape.end(), ", "));
}

nb::module_ numpy() {
	return nb::module_::import_("numpy");
}

} // namespace

nb::object property_view(const std::shared_ptr<Property> &property) {
	auto *holder = new std::shared_ptr<Property>(property);
	nb::capsule owner(holder, [](void *p) noexcept {
		delete static_cast<std::shared_ptr<Property> *>(p);
	});

	switch(property->dtype()) {
	case DType::FLOAT64:
		return typed_view<double>(property, owner);
	case DType::INT64:
		return typed_view<int64_t>(property, owner);
	case DType::INT32:
		return typed_view<int32_t>(property, owner);
	}
	throw std::logic_error("Unknown dtype");
}

const char *numpy_dtype(DType dtype) {
	switch(dtype) {
	case DType::FLOAT64:
		return "float64";
	case DType::INT64:
		return "int64";
	case DType::INT32:
		return "int32";
	}
	throw std::logic_error("Unknown dtype");
}

nb::object as_array(nb::handle obj) {
	return numpy().attr("asarray")(obj);
}

nb::object as_contiguous(nb::handle obj, const char *dtype) {
	return numpy().attr("ascontiguousarray")(obj, "dtype"_a = dtype);
}

std::vector<std::size_t> array_shape(nb::handle array) {
	std::vector<std::size_t> shape;
	for(auto dim : array.attr("shape")) {
		shape.push_back(nb::cast<std::size_t>(dim));
	}
	return shape;
}

DType infer_dtype(nb::handle array) {
	nb::object dtype = array.attr("dtype");
	auto kind = nb::cast<std::string>(dtype.attr("kind"));
	if(kind == "f") {
		return DType::FLOAT64;
	}
	if(kind == "i" || kind == "u" || kind == "b") {
		return (nb::cast<std::string>(dtype.attr("name")) == "int32") ? DType::INT32 : DType::INT64;
	}
	throw nb::type_error(("Cannot store arrays of dtype '" + nb::cast<std::string>(nb::str(dtype)) + "' as properties: use floats or integers").c_str());
}

void copy_into(Property &property, nb::handle array) {
	auto buffer = nb::cast<nb::ndarray<nb::ro, nb::c_contig, nb::device::cpu>>(array);
	std::size_t item_size = (property.dtype() == DType::INT32) ? sizeof(int32_t) : 8;
	if(buffer.size() != property.size() || buffer.itemsize() != item_size) {
		throw std::logic_error("copy_into(): size mismatch");
	}

	if(property.size() == 0) {
		return;
	}

	switch(property.dtype()) {
	case DType::FLOAT64:
		std::memcpy(property.data<double>(), buffer.data(), buffer.nbytes());
		break;
	case DType::INT64:
		std::memcpy(property.data<int64_t>(), buffer.data(), buffer.nbytes());
		break;
	case DType::INT32:
		std::memcpy(property.data<int32_t>(), buffer.data(), buffer.nbytes());
		break;
	}
}

std::shared_ptr<Property> property_from_array(nb::handle array, DType dtype) {
	nb::object contiguous = as_contiguous(array, numpy_dtype(dtype));
	auto shape = array_shape(contiguous);
	if(shape.empty()) {
		throw nb::value_error("Property arrays must have at least one dimension (one row per particle)");
	}

	std::vector<std::size_t> row_shape(shape.begin() + 1, shape.end());
	auto property = std::make_shared<Property>(dtype, shape[0], row_shape);
	copy_into(*property, contiguous);
	return property;
}

nb::object owning_array(std::vector<vec3> &&data) {
	auto *holder = new std::vector<vec3>(std::move(data));
	nb::capsule owner(holder, [](void *p) noexcept {
		delete static_cast<std::vector<vec3> *>(p);
	});
	std::size_t shape[2] = { holder->size(), 3 };
	return nb::ndarray<nb::numpy, double>(reinterpret_cast<double *>(holder->data()), 2, shape, owner).cast();
}

std::optional<std::vector<int64_t>> optional_selection(nb::handle selection, std::size_t N) {
	if(selection.is_none()) {
		return std::nullopt;
	}
	return to_indices(selection, N);
}

std::vector<vec3> vectors_from_array(nb::handle input) {
	nb::object array = as_contiguous(input, "float64");
	auto shape = array_shape(array);
	if(shape.size() != 2 || shape[1] != 3) {
		throw nb::value_error("Expected an array of shape (M, 3)");
	}
	auto data = nb::cast<nb::ndarray<const double, nb::c_contig, nb::device::cpu>>(array).data();
	const vec3 *vectors = reinterpret_cast<const vec3 *>(data);
	return std::vector<vec3>(vectors, vectors + shape[0]);
}

std::vector<double> doubles_from_array(nb::handle input, std::size_t N, const char *what) {
	nb::object array = as_contiguous(input, "float64");
	if(array_shape(array) != std::vector<std::size_t> { N }) {
		throw nb::value_error(fmt::format("{} must have shape ({},)", what, N).c_str());
	}
	auto data = nb::cast<nb::ndarray<const double, nb::c_contig, nb::device::cpu>>(array).data();
	return std::vector<double>(data, data + N);
}

std::vector<int64_t> to_indices(nb::handle selection, std::size_t N) {
	nb::object array = as_array(selection);
	if(nb::cast<std::string>(array.attr("dtype").attr("kind")) == "b") {
		if(array_shape(array) != std::vector<std::size_t> { N }) {
			throw nb::value_error(fmt::format("A boolean mask must have shape ({},)", N).c_str());
		}
		array = nb::module_::import_("numpy").attr("flatnonzero")(array);
	}
	array = as_contiguous(array.attr("ravel")(), "int64");
	auto data = nb::cast<nb::ndarray<const int64_t, nb::c_contig, nb::device::cpu>>(array);
	return std::vector<int64_t>(data.data(), data.data() + data.size());
}

void assign_property(Frame &frame, const std::string &name, nb::handle value) {
	nb::module_ np = numpy();
	nb::object array = as_array(value);
	const PropertySpec *spec = reserved_property_spec(name);

	auto try_broadcast = [&np, &array](const std::vector<std::size_t> &shape) -> nb::object {
		nb::list target;
		for(auto dim : shape) {
			target.append(dim);
		}
		try {
			return np.attr("broadcast_to")(array, nb::tuple(target));
		}
		catch(nb::python_error &e) {
			if(!e.matches(PyExc_ValueError)) {
				throw;
			}
			return nb::none();
		}
	};

	if(frame.has(name)) {
		auto property = frame.property(name);
		nb::object broadcast = try_broadcast(property->shape());
		if(!broadcast.is_none()) {
			copy_into(*property, as_contiguous(broadcast, numpy_dtype(property->dtype())));
			return;
		}
		if(spec != nullptr) {
			throw nb::value_error(fmt::format("Cannot assign an array of shape ({}) to property '{}', whose shape is ({})",
					shape_string(array_shape(array)), name, shape_string(property->shape())).c_str());
		}
	}

	std::shared_ptr<Property> property;
	if(spec != nullptr) {
		std::vector<std::size_t> shape { frame.N() };
		shape.insert(shape.end(), spec->row_shape.begin(), spec->row_shape.end());
		nb::object broadcast = try_broadcast(shape);
		if(broadcast.is_none()) {
			throw nb::value_error(fmt::format("Cannot assign an array of shape ({}) to property '{}', which must have shape ({})",
					shape_string(array_shape(array)), name, shape_string(shape)).c_str());
		}
		property = property_from_array(broadcast, spec->dtype);
	}
	else {
		DType dtype = infer_dtype(array);
		if(array_shape(array).empty()) {
			array = try_broadcast({ frame.N() });
		}
		property = property_from_array(array, dtype);
	}

	frame.set_property(name, property);
}

} // namespace ba::python
