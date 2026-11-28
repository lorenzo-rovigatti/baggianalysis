/*
 * Property.cpp
 */

#include <baggianalysis/data/Property.h>

#include <algorithm>
#include <functional>
#include <numeric>

namespace ba {

std::string dtype_name(DType dtype) {
	switch(dtype) {
	case DType::FLOAT64:
		return "float64";
	case DType::INT64:
		return "int64";
	case DType::INT32:
		return "int32";
	}
	return "unknown";
}

Property::Property(DType dtype, std::size_t rows, std::vector<std::size_t> row_shape) :
				_dtype(dtype),
				_rows(rows),
				_row_shape(std::move(row_shape)) {
	_row_size = std::accumulate(_row_shape.begin(), _row_shape.end(), std::size_t(1), std::multiplies<std::size_t>());

	switch(_dtype) {
	case DType::FLOAT64:
		_data = std::vector<double>(size(), 0.);
		break;
	case DType::INT64:
		_data = std::vector<int64_t>(size(), 0);
		break;
	case DType::INT32:
		_data = std::vector<int32_t>(size(), 0);
		break;
	}
}

std::vector<std::size_t> Property::shape() const {
	std::vector<std::size_t> full_shape { _rows };
	full_shape.insert(full_shape.end(), _row_shape.begin(), _row_shape.end());
	return full_shape;
}

std::shared_ptr<Property> Property::clone() const {
	return std::make_shared<Property>(*this);
}

std::shared_ptr<Property> Property::take_rows(const std::vector<std::size_t> &rows) const {
	auto result = clone();
	result->_keep_rows(rows);
	return result;
}

void Property::_append_row() {
	std::visit([this](auto &vec) {
		vec.resize(vec.size() + _row_size);
	}, _data);
	_rows++;
}

void Property::_keep_rows(const std::vector<std::size_t> &rows) {
	std::visit([this, &rows](auto &vec) {
		using vector_type = std::decay_t<decltype(vec)>;
		vector_type new_vec(rows.size() * _row_size);
		for(std::size_t i = 0; i < rows.size(); i++) {
			std::copy_n(vec.begin() + rows[i] * _row_size, _row_size, new_vec.begin() + i * _row_size);
		}
		vec = std::move(new_vec);
	}, _data);
	_rows = rows.size();
}

} /* namespace ba */
