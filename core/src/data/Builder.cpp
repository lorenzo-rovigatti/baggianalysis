/*
 * Builder.cpp
 */

#include <baggianalysis/data/Builder.h>

#include <spdlog/fmt/fmt.h>

#include <algorithm>

namespace ba {

namespace {

/// Keep only the links whose particles are all kept, and update their indices
template<std::size_t K>
void filter_links(LinkList<K> &links, const std::vector<int64_t> &new_index) {
	LinkList<K> kept;
	kept.type_map = links.type_map;
	for(std::size_t i = 0; i < links.size(); i++) {
		std::array<int64_t, K> updated;
		bool keep = true;
		for(std::size_t k = 0; k < K && keep; k++) {
			updated[k] = new_index[links.particles[i][k]];
			keep = updated[k] != -1;
		}
		if(keep) {
			kept.particles.push_back(updated);
			kept.types.push_back(links.types[i]);
		}
	}
	links = std::move(kept);
}

} // namespace

Builder::Builder(const Box &box) :
				_box(box) {
	Frame empty(0);
	_type_map = std::make_shared<TypeMap>();
	for(const auto &name : empty.property_names()) {
		_properties[name] = empty.property(name)->clone();
	}
}

Builder Builder::from_frame(const Frame &frame) {
	Builder builder(frame.box());
	builder._time = frame.time();
	builder._step = frame.step();
	builder._attributes = frame.attributes();
	builder._type_map = std::make_shared<TypeMap>(*frame.type_map());

	builder._properties.clear();
	for(const auto &name : frame.property_names()) {
		builder._properties[name] = frame.property(name)->clone();
	}

	for(auto id : frame.ids()) {
		builder._ids_in_use.insert(id);
		builder._max_id = std::max(builder._max_id, id);
	}

	if(frame.topology() != nullptr) {
		builder._bonds = frame.topology()->bonds();
		builder._angles = frame.topology()->angles();
		builder._dihedrals = frame.topology()->dihedrals();
		builder._impropers = frame.topology()->impropers();
	}

	return builder;
}

std::size_t Builder::N() const {
	return _properties.at("positions")->rows();
}

std::size_t Builder::add_particle(const std::string &type, const vec3 &position, std::optional<int64_t> id) {
	int64_t new_id = id.value_or(_max_id + 1);
	if(_ids_in_use.count(new_id) > 0) {
		throw std::invalid_argument(fmt::format("A particle with id {} already exists", new_id));
	}

	std::size_t row = N();
	for(auto &pair : _properties) {
		pair.second->_append_row();
	}

	reinterpret_cast<vec3 *>(_properties["positions"]->data<double>())[row] = position;
	_properties["types"]->data<int32_t>()[row] = _type_map->add(type);
	_properties["ids"]->data<int64_t>()[row] = new_id;

	_ids_in_use.insert(new_id);
	_max_id = std::max(_max_id, new_id);

	return row;
}

void Builder::remove_particles(const std::vector<int64_t> &rows) {
	std::size_t old_N = N();
	std::vector<bool> removed(old_N, false);
	for(auto row : rows) {
		_check_row(row);
		removed[row] = true;
	}

	std::vector<std::size_t> kept_rows;
	std::vector<int64_t> new_index(old_N, -1);
	for(std::size_t i = 0; i < old_N; i++) {
		if(!removed[i]) {
			new_index[i] = kept_rows.size();
			kept_rows.push_back(i);
		}
	}

	for(auto &pair : _properties) {
		pair.second->_keep_rows(kept_rows);
	}

	filter_links(_bonds, new_index);
	filter_links(_angles, new_index);
	filter_links(_dihedrals, new_index);
	filter_links(_impropers, new_index);

	_ids_in_use.clear();
	_max_id = -1;
	const int64_t *ids = _properties["ids"]->data<int64_t>();
	for(std::size_t i = 0; i < N(); i++) {
		_ids_in_use.insert(ids[i]);
		_max_id = std::max(_max_id, ids[i]);
	}
}

void Builder::_check_row(int64_t row) const {
	if(row < 0 || static_cast<std::size_t>(row) >= N()) {
		throw std::out_of_range(fmt::format("Particle index {} is out of range (the builder contains {} particles)", row, N()));
	}
}

template<std::size_t K>
std::size_t Builder::_add_link(LinkList<K> &links, const std::array<int64_t, K> &particles, const std::string &type) {
	for(auto p : particles) {
		_check_row(p);
	}
	links.add(particles, type);
	return links.size() - 1;
}

std::size_t Builder::add_bond(int64_t p, int64_t q, const std::string &type) {
	return _add_link(_bonds, { p, q }, type);
}

std::size_t Builder::add_angle(int64_t p, int64_t q, int64_t r, const std::string &type) {
	return _add_link(_angles, { p, q, r }, type);
}

std::size_t Builder::add_dihedral(int64_t p, int64_t q, int64_t r, int64_t s, const std::string &type) {
	return _add_link(_dihedrals, { p, q, r, s }, type);
}

std::size_t Builder::add_improper(int64_t p, int64_t q, int64_t r, int64_t s, const std::string &type) {
	return _add_link(_impropers, { p, q, r, s }, type);
}

std::shared_ptr<Frame> Builder::build() const {
	auto type_map = std::make_shared<TypeMap>(*_type_map);
	if(type_map->size() == 0) {
		type_map->add(Frame::DEFAULT_TYPE);
	}

	auto frame = std::make_shared<Frame>(N(), type_map);
	frame->set_box(_box);
	frame->set_time(_time);
	frame->set_step(_step);
	frame->attributes() = _attributes;

	for(const auto &pair : _properties) {
		frame->set_property(pair.first, pair.second->clone());
	}

	frame->set_topology(std::make_shared<Topology>(N(), _bonds, _angles, _dihedrals, _impropers));

	return frame;
}

} /* namespace ba */
