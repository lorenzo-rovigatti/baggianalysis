/*
 * defs.h
 *
 * Basic types used throughout the core library.
 */

#ifndef BAGGIANALYSIS_DEFS_H_
#define BAGGIANALYSIS_DEFS_H_

#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>

namespace ba {

constexpr double PI = 3.14159265358979323846;

using vec3 = glm::dvec3;
using mat3 = glm::dmat3;

// vec3 and mat3 are reinterpreted as contiguous doubles when they are stored in (and viewed from) flat buffers
static_assert(sizeof(vec3) == 3 * sizeof(double) && std::is_standard_layout_v<vec3>, "vec3 must be three contiguous doubles");
static_assert(sizeof(mat3) == 9 * sizeof(double) && std::is_standard_layout_v<mat3>, "mat3 must be nine contiguous doubles");

/**
 * @brief Thrown when something is looked up by a name that does not exist (e.g. a type or a property).
 *
 * It derives from std::out_of_range; the Python bindings turn it into a KeyError.
 */
class NotFoundError : public std::out_of_range {
public:
	using std::out_of_range::out_of_range;
};

/**
 * @brief A non-owning view over a contiguous array (a minimal stand-in for C++20's std::span).
 */
template<typename T>
class Span {
public:
	Span() = default;
	Span(T *data, std::size_t size) :
					_data(data),
					_size(size) {
	}

	/// Allows e.g. Span<vec3> -> Span<const vec3>
	template<typename U, typename = std::enable_if_t<std::is_convertible_v<U (*)[], T (*)[]>>>
	Span(const Span<U> &other) :
					_data(other.data()),
					_size(other.size()) {
	}

	T *data() const {
		return _data;
	}

	std::size_t size() const {
		return _size;
	}

	bool empty() const {
		return _size == 0;
	}

	T &operator[](std::size_t i) const {
		return _data[i];
	}

	T &at(std::size_t i) const {
		if(i >= _size) {
			throw std::out_of_range("Span index out of range");
		}
		return _data[i];
	}

	T *begin() const {
		return _data;
	}

	T *end() const {
		return _data + _size;
	}

private:
	T *_data = nullptr;
	std::size_t _size = 0;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_DEFS_H_ */
