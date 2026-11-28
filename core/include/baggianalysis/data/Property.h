/*
 * Property.h
 *
 * A per-particle array: one row per particle, each row with a fixed (possibly multi-dimensional) shape. A property with
 * row shape {} stores one scalar per particle, {3} one vector, {3, 3} one matrix.
 *
 * Properties are always handled through shared_ptr. Views of the data (e.g. numpy arrays) hold a reference to the
 * property, so that they stay valid even after the property has been removed from its frame or the frame destroyed.
 * The number of rows can be changed only by the Builder.
 */

#ifndef BAGGIANALYSIS_DATA_PROPERTY_H_
#define BAGGIANALYSIS_DATA_PROPERTY_H_

#include "../defs.h"

#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace ba {

enum class DType {
	FLOAT64,
	INT64,
	INT32
};

template<typename T> constexpr DType dtype_of();
template<> constexpr DType dtype_of<double>() { return DType::FLOAT64; }
template<> constexpr DType dtype_of<int64_t>() { return DType::INT64; }
template<> constexpr DType dtype_of<int32_t>() { return DType::INT32; }

std::string dtype_name(DType dtype);

class Builder;

class Property {
public:
	/// Create a zero-initialised property
	Property(DType dtype, std::size_t rows, std::vector<std::size_t> row_shape = {});

	template<typename T>
	static std::shared_ptr<Property> make(std::size_t rows, std::vector<std::size_t> row_shape = {}) {
		return std::make_shared<Property>(dtype_of<T>(), rows, std::move(row_shape));
	}

	DType dtype() const {
		return _dtype;
	}

	/// The number of rows (that is, of particles)
	std::size_t rows() const {
		return _rows;
	}

	/// The shape of each row
	const std::vector<std::size_t> &row_shape() const {
		return _row_shape;
	}

	/// The number of scalars per row (the product of the row shape)
	std::size_t row_size() const {
		return _row_size;
	}

	/// The full shape: rows followed by the row shape
	std::vector<std::size_t> shape() const;

	/// The total number of scalars
	std::size_t size() const {
		return _rows * _row_size;
	}

	/// A pointer to the (row-major) data. Throws if T does not match the dtype
	template<typename T>
	T *data() {
		_check_dtype<T>();
		return std::get<std::vector<T>>(_data).data();
	}

	template<typename T>
	const T *data() const {
		_check_dtype<T>();
		return std::get<std::vector<T>>(_data).data();
	}

	/// A deep copy
	std::shared_ptr<Property> clone() const;

	/// A new property that contains only the given rows, in the given order. Indices are not checked
	std::shared_ptr<Property> take_rows(const std::vector<std::size_t> &rows) const;

	/// True if dtype and row shape are the same
	bool same_layout(const Property &other) const {
		return _dtype == other._dtype && _row_shape == other._row_shape;
	}

private:
	friend class Builder;

	template<typename T>
	void _check_dtype() const {
		if(dtype_of<T>() != _dtype) {
			throw std::invalid_argument("Property data requested as " + dtype_name(dtype_of<T>()) + ", but the property stores " + dtype_name(_dtype));
		}
	}

	/// Append a zero-initialised row (used by Builder)
	void _append_row();
	/// Keep only the given rows, in the given order (used by Builder)
	void _keep_rows(const std::vector<std::size_t> &rows);

	DType _dtype;
	std::size_t _rows;
	std::vector<std::size_t> _row_shape;
	std::size_t _row_size;
	std::variant<std::vector<double>, std::vector<int64_t>, std::vector<int32_t>> _data;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DATA_PROPERTY_H_ */
