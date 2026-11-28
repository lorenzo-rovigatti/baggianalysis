/*
 * OxDNAReader.cpp
 */

#include <baggianalysis/io/OxDNAReader.h>

#include <fast_double_parser/fast_double_parser.h>
#include <spdlog/fmt/fmt.h>

#include <glm/geometric.hpp>

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace ba {

namespace {

bool is_blank(char c) {
	return c == ' ' || c == '\t' || c == '\r';
}

/// Parse the doubles of a line, stopping at its end. Throws if the line contains anything else
std::size_t parse_doubles(const char *begin, const char *end, double *out, std::size_t max_values, const std::string &context) {
	std::size_t n = 0;
	const char *p = begin;
	while(true) {
		while(p < end && is_blank(*p)) {
			p++;
		}
		if(p >= end) {
			break;
		}
		if(n == max_values) {
			throw std::runtime_error(fmt::format("{}: too many values on a line (at most {} are expected)", context, max_values));
		}

		const char *next = fast_double_parser::parse_number(p, out + n);
		if(next == nullptr || next > end) {
			// fall back on strtod, which also handles e.g. leading '+' signs, "inf" and "nan"
			char *strtod_end;
			out[n] = std::strtod(p, &strtod_end);
			next = strtod_end;
			if(next == p || next > end) {
				throw std::runtime_error(fmt::format("{}: '{}' is not a valid line", context, std::string(begin, end)));
			}
		}
		if(next < end && !is_blank(*next)) {
			throw std::runtime_error(fmt::format("{}: '{}' is not a valid line", context, std::string(begin, end)));
		}
		p = next;
		n++;
	}
	return n;
}

/// The part of a header line ("x = values") after the '=' sign
std::string header_value(const std::string &line, char key, const std::string &context) {
	std::size_t start = line.find_first_not_of(" \t");
	std::size_t equal = line.find('=');
	if(start == std::string::npos || line[start] != key || equal == std::string::npos) {
		throw std::runtime_error(fmt::format("{}: expected a '{} = ...' line, found '{}'", context, key, line));
	}
	return line.substr(equal + 1);
}

/// Gram-Schmidt on the columns, in the same order as glm::orthonormalize
mat3 orthonormalise(const mat3 &m) {
	mat3 r = m;
	r[0] = glm::normalize(r[0]);
	r[1] = glm::normalize(r[1] - r[0] * glm::dot(r[0], m[1]));
	r[2] = r[2] - r[1] * glm::dot(r[1], m[2]);
	r[2] = glm::normalize(r[2] - r[0] * glm::dot(r[0], m[2]));
	return r;
}

} // namespace

OxDNAReader::OxDNAReader(std::vector<std::string> files, const std::string &topology_file, const std::string &topology_format, double dt) :
				_files(std::move(files)) {
	_dt = dt;
	if(_files.empty()) {
		throw std::invalid_argument("At least one file is needed to build an oxDNA reader");
	}

	if(!topology_file.empty()) {
		OxDNATopology top = read_oxdna_topology(topology_file, topology_format);
		_N = top.N;
		_type_map = std::make_shared<TypeMap>();
		if(top.types.empty()) {
			_type_map->add(Frame::DEFAULT_TYPE);
		}
		for(const auto &name : top.types) {
			_type_ids.push_back(_type_map->add(name));
		}
		if(_N.has_value()) {
			_topology = std::make_shared<Topology>(*_N, std::move(top.bonds));
		}
	}
	else {
		_type_map = std::make_shared<TypeMap>(std::vector<std::string> { Frame::DEFAULT_TYPE });
	}

	for(std::size_t i = 0; i < _files.size(); i++) {
		_index_file(i);
	}
}

void OxDNAReader::_index_file(std::size_t file_idx) {
	const std::string &path = _files[file_idx];
	std::ifstream in(path, std::ios::binary);
	if(!in.good()) {
		throw std::runtime_error(fmt::format("Cannot open the oxDNA file '{}'", path));
	}

	// find the lines that start with 't', which are the first line of each frame
	std::vector<std::streamoff> starts;
	std::vector<char> buffer(1 << 20);
	std::streamoff position = 0;
	bool at_line_start = true;
	while(in) {
		in.read(buffer.data(), buffer.size());
		std::streamsize n_read = in.gcount();
		for(std::streamsize k = 0; k < n_read; k++) {
			char c = buffer[k];
			if(at_line_start && c == 't') {
				starts.push_back(position + k);
			}
			at_line_start = (c == '\n');
		}
		position += n_read;
	}
	std::streamoff file_size = position;

	if(starts.empty()) {
		throw std::runtime_error(fmt::format("'{}' does not contain any oxDNA frame (no line starts with 't')", path));
	}

	in.clear();
	for(std::size_t i = 0; i < starts.size(); i++) {
		FrameLocation location;
		location.file = file_idx;
		location.start = starts[i];
		location.end = (i + 1 < starts.size()) ? starts[i + 1] : file_size;

		in.seekg(location.start);
		std::string line;
		std::getline(in, line);
		std::string context = fmt::format("{}, frame {}", path, i);
		std::string value = header_value(line, 't', context);

		// integer steps are parsed exactly, other values are used as times
		std::size_t first = value.find_first_not_of(" \t\r");
		std::size_t last = value.find_last_not_of(" \t\r");
		if(first == std::string::npos) {
			throw std::runtime_error(fmt::format("{}: the 't' line does not contain a value", context));
		}
		const char *b = value.data() + first;
		const char *e = value.data() + last + 1;
		int64_t step;
		auto [ptr, ec] = std::from_chars(b, e, step);
		if(ec == std::errc() && ptr == e) {
			location.step = step;
			location.time = step * _dt;
		}
		else {
			double t;
			if(parse_doubles(b, e, &t, 1, context) != 1) {
				throw std::runtime_error(fmt::format("{}: invalid 't' line '{}'", context, line));
			}
			location.time = t;
		}

		_index.push_back(location);
	}
}

std::vector<std::optional<int64_t>> OxDNAReader::steps() {
	std::vector<std::optional<int64_t>> result;
	for(const auto &location : _index) {
		result.push_back(location.step);
	}
	return result;
}

std::vector<double> OxDNAReader::times() {
	std::vector<double> result;
	for(const auto &location : _index) {
		result.push_back(location.time);
	}
	return result;
}

std::shared_ptr<Frame> OxDNAReader::read_frame(std::size_t i) {
	_check_index(i);
	const FrameLocation &location = _index[i];
	const std::string &path = _files[location.file];
	std::string context = fmt::format("{}, frame {}", path, i);

	std::ifstream in(path, std::ios::binary);
	if(!in.good()) {
		throw std::runtime_error(fmt::format("Cannot open the oxDNA file '{}'", path));
	}
	std::string text(location.end - location.start, '\0');
	in.seekg(location.start);
	in.read(text.data(), text.size());

	// split the frame into lines, skipping empty ones
	std::vector<std::pair<const char *, const char *>> lines;
	const char *p = text.data();
	const char *text_end = p + text.size();
	while(p < text_end) {
		const char *line_end = static_cast<const char *>(std::memchr(p, '\n', text_end - p));
		if(line_end == nullptr) {
			line_end = text_end;
		}
		const char *q = p;
		while(q < line_end && is_blank(*q)) {
			q++;
		}
		if(q < line_end) {
			lines.emplace_back(p, line_end);
		}
		p = line_end + 1;
	}

	if(lines.size() < 3) {
		throw std::runtime_error(fmt::format("{}: the header is incomplete", context));
	}

	std::size_t N = lines.size() - 3;
	if(_N.has_value() && N != *_N) {
		throw std::runtime_error(fmt::format("{}: the frame contains {} particles, but the topology says {}", context, N, *_N));
	}

	auto frame = std::make_shared<Frame>(N, _type_map);
	frame->set_step(location.step);
	frame->set_time(location.time);

	// box
	double values[15];
	std::string box_values = header_value(std::string(lines[1].first, lines[1].second), 'b', context);
	if(parse_doubles(box_values.data(), box_values.data() + box_values.size(), values, 3, context) != 3) {
		throw std::runtime_error(fmt::format("{}: the 'b' line should contain three values", context));
	}
	frame->set_box(Box::orthorhombic(vec3(values[0], values[1], values[2])));

	// energies
	std::string energy_values = header_value(std::string(lines[2].first, lines[2].second), 'E', context);
	std::size_t n_energies = parse_doubles(energy_values.data(), energy_values.data() + energy_values.size(), values, 15, context);
	const char *energy_names[] = { "energy_total", "energy_potential", "energy_kinetic" };
	for(std::size_t k = 0; k < std::min<std::size_t>(n_energies, 3); k++) {
		frame->attributes()[energy_names[k]] = values[k];
	}

	if(N == 0) {
		frame->set_topology(_topology);
		return frame;
	}

	// particles: the first line sets the number of columns
	std::size_t n_columns = parse_doubles(lines[3].first, lines[3].second, values, 15, context);
	if(n_columns != 3 && n_columns != 9 && n_columns != 15) {
		throw std::runtime_error(fmt::format("{}: particle lines should have 3, 9 or 15 columns, found {}", context, n_columns));
	}

	auto positions = frame->positions();
	Span<mat3> orientations;
	Span<vec3> velocities, angular_velocities;
	if(n_columns >= 9) {
		auto data = frame->add_property("orientations")->data<double>();
		orientations = Span<mat3>(reinterpret_cast<mat3 *>(data), N);
	}
	if(n_columns == 15) {
		frame->add_property("velocities");
		frame->add_property("angular_velocities");
		velocities = frame->vectors("velocities");
		angular_velocities = frame->vectors("angular_velocities");
	}

	for(std::size_t i = 0; i < N; i++) {
		const auto &line = lines[3 + i];
		if(i > 0) {
			std::size_t n = parse_doubles(line.first, line.second, values, 15, context);
			if(n != n_columns) {
				throw std::runtime_error(fmt::format("{}: particle {} has {} columns, but the first particle has {}", context, i, n, n_columns));
			}
		}

		positions[i] = vec3(values[0], values[1], values[2]);
		if(n_columns >= 9) {
			vec3 a1 = glm::normalize(vec3(values[3], values[4], values[5]));
			vec3 a3 = glm::normalize(vec3(values[6], values[7], values[8]));
			orientations[i] = orthonormalise(mat3(a1, glm::cross(a3, a1), a3));
		}
		if(n_columns == 15) {
			velocities[i] = vec3(values[9], values[10], values[11]);
			angular_velocities[i] = vec3(values[12], values[13], values[14]);
		}
	}

	if(!_type_ids.empty()) {
		std::copy(_type_ids.begin(), _type_ids.end(), frame->types().begin());
	}
	frame->set_topology(_topology);

	return frame;
}

} /* namespace ba */
