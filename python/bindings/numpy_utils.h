/*
 * numpy_utils.h
 *
 * Conversions between core types and numpy arrays:
 *   - a type caster that turns ba::vec3 into a (3,) numpy array and accepts any sequence of three numbers;
 *   - zero-copy views of Property buffers;
 *   - helpers to turn arbitrary Python objects into contiguous arrays.
 */

#ifndef BAGGIANALYSIS_PYTHON_NUMPY_UTILS_H_
#define BAGGIANALYSIS_PYTHON_NUMPY_UTILS_H_

#include "bindings.h"

#include <baggianalysis/data/Frame.h>
#include <baggianalysis/data/Property.h>
#include <baggianalysis/defs.h>

#include <nanobind/ndarray.h>

#include <memory>
#include <optional>
#include <vector>

namespace nanobind::detail {

template<>
struct type_caster<ba::vec3> {
	NB_TYPE_CASTER(ba::vec3, const_name("numpy.ndarray[float64, (3,)]"))

	bool from_python(handle src, uint8_t, cleanup_list *) noexcept {
		PyObject *seq = PySequence_Fast(src.ptr(), "");
		if(seq == nullptr) {
			PyErr_Clear();
			return false;
		}

		bool ok = PySequence_Fast_GET_SIZE(seq) == 3;
		for(Py_ssize_t i = 0; ok && i < 3; i++) {
			double v = PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, i));
			if(v == -1. && PyErr_Occurred()) {
				PyErr_Clear();
				ok = false;
			}
			value[i] = v;
		}

		Py_DECREF(seq);
		return ok;
	}

	static handle from_cpp(const ba::vec3 &v, rv_policy, cleanup_list *) noexcept {
		try {
			double *data = new double[3] { v.x, v.y, v.z };
			capsule owner(data, [](void *p) noexcept {
				delete[] static_cast<double *>(p);
			});
			return ndarray<numpy, double, shape<3>>(data, { 3 }, owner).cast().release();
		}
		catch(...) {
			return handle();
		}
	}
};

} // namespace nanobind::detail

namespace ba::python {

/// A writable numpy view of the property's buffer. The view keeps the property alive
nb::object property_view(const std::shared_ptr<Property> &property);

/// The numpy dtype name corresponding to the given dtype
const char *numpy_dtype(DType dtype);

/// np.asarray(obj)
nb::object as_array(nb::handle obj);

/// np.ascontiguousarray(obj, dtype=dtype)
nb::object as_contiguous(nb::handle obj, const char *dtype);

/// The shape of a numpy array, as a vector
std::vector<std::size_t> array_shape(nb::handle array);

/// The DType that best represents the given numpy array (int32 stays int32, other integers and bools become int64,
/// floats become float64). Throws for other kinds (e.g. complex numbers or strings)
DType infer_dtype(nb::handle array);

/// Copy the content of a C-contiguous numpy array with the right dtype and size into the property's buffer
void copy_into(Property &property, nb::handle array);

/// A new property with the given dtype, filled with the content of the given C-contiguous array, whose first axis
/// is the row axis
std::shared_ptr<Property> property_from_array(nb::handle array, DType dtype);

/// Convert a selection (a sequence of indices or a boolean mask of length N) to a list of indices
std::vector<int64_t> to_indices(nb::handle selection, std::size_t N);

/**
 * @brief Store value in the property called name, using numpy's broadcasting rules.
 *
 * If the property exists and value can be broadcast to its shape, the values are written in place (so existing views
 * see the change). Otherwise a new property is created from value (with an inferred dtype, unless the name is
 * reserved) and replaces the old one, if any.
 */
void assign_property(Frame &frame, const std::string &name, nb::handle value);

/// A numpy array that takes ownership of the given vector
template<typename T>
nb::object owning_array(std::vector<T> &&data, std::vector<std::size_t> shape) {
	auto *holder = new std::vector<T>(std::move(data));
	nb::capsule owner(holder, [](void *p) noexcept {
		delete static_cast<std::vector<T> *>(p);
	});
	return nb::ndarray<nb::numpy, T>(holder->data(), shape.size(), shape.data(), owner).cast();
}

/// A (M, 3) numpy array that takes ownership of the given vectors
nb::object owning_array(std::vector<vec3> &&data);

/// None -> nullopt, otherwise to_indices(selection, N)
std::optional<std::vector<int64_t>> optional_selection(nb::handle selection, std::size_t N);

/// The rows of an array-like of shape (M, 3)
std::vector<vec3> vectors_from_array(nb::handle array);

/// The values of an array-like of shape (N,)
std::vector<double> doubles_from_array(nb::handle array, std::size_t N, const char *what);

} // namespace ba::python

#endif /* BAGGIANALYSIS_PYTHON_NUMPY_UTILS_H_ */
