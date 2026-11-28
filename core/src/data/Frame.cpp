/*
 * Frame.cpp
 */

#include <baggianalysis/data/Frame.h>
#include <baggianalysis/data/Topology.h>

#include <spdlog/fmt/fmt.h>

#include <numeric>

namespace ba {

namespace {

const std::map<std::string, PropertySpec> RESERVED_PROPERTIES = {
	{"positions", {DType::FLOAT64, {3}}},
	{"ids", {DType::INT64, {}}},
	{"types", {DType::INT32, {}}},
	{"velocities", {DType::FLOAT64, {3}}},
	{"angular_velocities", {DType::FLOAT64, {3}}},
	{"masses", {DType::FLOAT64, {}}},
	{"charges", {DType::FLOAT64, {}}},
	{"orientations", {DType::FLOAT64, {3, 3}}},
};

bool is_mandatory(const std::string &name) {
	return name == "positions" || name == "ids" || name == "types";
}

} // namespace

const PropertySpec *reserved_property_spec(const std::string &name) {
	auto it = RESERVED_PROPERTIES.find(name);
	return (it == RESERVED_PROPERTIES.end()) ? nullptr : &it->second;
}

Frame::Frame(std::size_t N, std::shared_ptr<TypeMap> type_map) :
				_N(N),
				_type_map(type_map) {
	if(_type_map == nullptr) {
		_type_map = std::make_shared<TypeMap>(std::vector<std::string> { DEFAULT_TYPE });
	}
	else if(_N > 0 && _type_map->size() == 0) {
		throw std::invalid_argument("The type map of a non-empty frame must contain at least one type");
	}

	add_property("positions");
	add_property("types");
	auto ids_data = add_property("ids")->data<int64_t>();
	std::iota(ids_data, ids_data + _N, int64_t(0));
}

void Frame::set_type_map(std::shared_ptr<TypeMap> type_map) {
	if(type_map == nullptr) {
		throw std::invalid_argument("The type map cannot be null");
	}
	for(auto type : types()) {
		if(type < 0 || static_cast<std::size_t>(type) >= type_map->size()) {
			throw std::invalid_argument(fmt::format("The new type map does not contain type id {}, which is used by the frame", type));
		}
	}
	_type_map = type_map;
}

int32_t Frame::type_id(const std::string &name) const {
	return _type_map->id(name);
}

void Frame::set_topology(std::shared_ptr<const Topology> topology) {
	if(topology != nullptr && topology->n_particles() != _N) {
		throw std::invalid_argument(fmt::format("The topology refers to {} particles, but the frame contains {}", topology->n_particles(), _N));
	}
	_topology = topology;
}

bool Frame::has(const std::string &name) const {
	return _properties.find(name) != _properties.end();
}

std::shared_ptr<Property> Frame::property(const std::string &name) {
	auto it = _properties.find(name);
	if(it == _properties.end()) {
		throw NotFoundError(fmt::format("The frame has no property named '{}'", name));
	}
	return it->second;
}

std::shared_ptr<const Property> Frame::property(const std::string &name) const {
	return const_cast<Frame *>(this)->property(name);
}

void Frame::_check_layout(const std::string &name, DType dtype, const std::vector<std::size_t> &row_shape) const {
	auto spec = reserved_property_spec(name);
	if(spec != nullptr && (spec->dtype != dtype || spec->row_shape != row_shape)) {
		throw std::invalid_argument(fmt::format("Property '{}' must be {} with row shape [{}] (got {} with row shape [{}])", name, dtype_name(spec->dtype),
				fmt::join(spec->row_shape.begin(), spec->row_shape.end(), ", "), dtype_name(dtype), fmt::join(row_shape.begin(), row_shape.end(), ", ")));
	}
}

std::shared_ptr<Property> Frame::add_property(const std::string &name, DType dtype, std::vector<std::size_t> row_shape) {
	if(has(name)) {
		throw std::invalid_argument(fmt::format("The frame already has a property named '{}'", name));
	}
	_check_layout(name, dtype, row_shape);

	auto p = std::make_shared<Property>(dtype, _N, std::move(row_shape));
	_properties.emplace(name, p);
	return p;
}

std::shared_ptr<Property> Frame::add_property(const std::string &name) {
	auto spec = reserved_property_spec(name);
	if(spec == nullptr) {
		throw std::invalid_argument(fmt::format("'{}' is not a reserved property name, so its dtype and row shape must be given", name));
	}
	return add_property(name, spec->dtype, spec->row_shape);
}

void Frame::set_property(const std::string &name, std::shared_ptr<Property> property) {
	if(property == nullptr) {
		throw std::invalid_argument("The property cannot be null");
	}
	if(property->rows() != _N) {
		throw std::invalid_argument(fmt::format("Property '{}' has {} rows, but the frame contains {} particles", name, property->rows(), _N));
	}
	_check_layout(name, property->dtype(), property->row_shape());

	_properties[name] = property;
}

void Frame::remove_property(const std::string &name) {
	if(is_mandatory(name)) {
		throw std::invalid_argument(fmt::format("Property '{}' cannot be removed", name));
	}
	if(_properties.erase(name) == 0) {
		throw NotFoundError(fmt::format("The frame has no property named '{}'", name));
	}
}

std::vector<std::string> Frame::property_names() const {
	std::vector<std::string> names;
	for(const auto &pair : _properties) {
		names.push_back(pair.first);
	}
	return names;
}

Span<vec3> Frame::positions() {
	return vectors("positions");
}

Span<const vec3> Frame::positions() const {
	return vectors("positions");
}

Span<int64_t> Frame::ids() {
	return values<int64_t>("ids");
}

Span<const int64_t> Frame::ids() const {
	return values<int64_t>("ids");
}

Span<int32_t> Frame::types() {
	return values<int32_t>("types");
}

Span<const int32_t> Frame::types() const {
	return values<int32_t>("types");
}

Span<vec3> Frame::vectors(const std::string &name) {
	auto p = property(name);
	if(p->dtype() != DType::FLOAT64 || p->row_shape() != std::vector<std::size_t> { 3 }) {
		throw std::invalid_argument(fmt::format("Property '{}' cannot be viewed as a list of vectors: it is not float64 with row shape [3]", name));
	}
	return Span<vec3>(reinterpret_cast<vec3 *>(p->data<double>()), _N);
}

Span<const vec3> Frame::vectors(const std::string &name) const {
	auto span = const_cast<Frame *>(this)->vectors(name);
	return Span<const vec3>(span.data(), span.size());
}

std::shared_ptr<Frame> Frame::copy() const {
	auto new_frame = std::make_shared<Frame>(*this);
	for(auto &pair : new_frame->_properties) {
		pair.second = pair.second->clone();
	}
	return new_frame;
}

std::shared_ptr<Frame> Frame::subset(const std::vector<int64_t> &rows) const {
	std::vector<bool> seen(_N, false);
	std::vector<std::size_t> unsigned_rows;
	unsigned_rows.reserve(rows.size());
	for(auto row : rows) {
		if(row < 0 || static_cast<std::size_t>(row) >= _N) {
			throw std::out_of_range(fmt::format("Particle index {} is out of range (the frame contains {} particles)", row, _N));
		}
		if(seen[row]) {
			throw std::invalid_argument(fmt::format("Particle index {} appears more than once", row));
		}
		seen[row] = true;
		unsigned_rows.push_back(row);
	}

	auto new_frame = std::make_shared<Frame>(rows.size(), _type_map);
	new_frame->_box = _box;
	new_frame->_time = _time;
	new_frame->_step = _step;
	new_frame->_attributes = _attributes;
	for(const auto &pair : _properties) {
		new_frame->_properties[pair.first] = pair.second->take_rows(unsigned_rows);
	}
	if(_topology != nullptr) {
		new_frame->_topology = std::make_shared<Topology>(_topology->subset(rows));
	}

	return new_frame;
}

} /* namespace ba */
