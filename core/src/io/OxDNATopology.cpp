/*
 * OxDNATopology.cpp
 */

#include <baggianalysis/io/OxDNATopology.h>

#include <spdlog/fmt/fmt.h>

#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace ba {

namespace {

std::vector<std::string> split(const std::string &line) {
	std::istringstream ss(line);
	std::vector<std::string> fields;
	std::string field;
	while(ss >> field) {
		fields.push_back(field);
	}
	return fields;
}

long long to_int(const std::string &s, const std::string &path, std::size_t line_number) {
	std::size_t pos = 0;
	long long value = 0;
	try {
		value = std::stoll(s, &pos);
	}
	catch(std::exception &) {
		pos = 0;
	}
	if(pos != s.size() || s.empty()) {
		throw std::runtime_error(fmt::format("{}, line {}: '{}' is not an integer", path, line_number, s));
	}
	return value;
}

/// Collects bonds given as neighbour lists, storing each unordered pair only once
class BondCollector {
public:
	void add(int64_t p, int64_t q) {
		auto key = std::make_pair(std::min(p, q), std::max(p, q));
		if(_seen.insert(key).second) {
			bonds.add({ key.first, key.second });
		}
	}

	Bonds bonds;

private:
	std::set<std::pair<int64_t, int64_t>> _seen;
};

std::ifstream open(const std::string &path) {
	std::ifstream in(path);
	if(!in.good()) {
		throw std::runtime_error(fmt::format("Cannot open the topology file '{}'", path));
	}
	return in;
}

std::vector<std::string> next_line(std::ifstream &in, const std::string &path, std::size_t &line_number, const char *what) {
	std::string line;
	if(!std::getline(in, line)) {
		throw std::runtime_error(fmt::format("{}: unexpected end of file while reading {}", path, what));
	}
	line_number++;
	return split(line);
}

OxDNATopology read_default(const std::string &path) {
	auto in = open(path);
	std::size_t line_number = 0;
	auto fields = next_line(in, path, line_number, "the header");
	if(fields.empty() || fields.size() > 2) {
		throw std::runtime_error(fmt::format("{}: the first line should contain N and, optionally, N_B", path));
	}

	OxDNATopology topology;
	auto N = to_int(fields[0], path, 1);
	auto N_B = (fields.size() == 2) ? to_int(fields[1], path, 1) : 0;
	if(N < 0 || N_B < 0 || N_B > N) {
		throw std::runtime_error(fmt::format("{}: invalid numbers of particles (N = {}, N_B = {})", path, N, N_B));
	}
	topology.N = N;
	topology.types.assign(N, "0");
	for(long long i = N - N_B; i < N; i++) {
		topology.types[i] = "1";
	}
	return topology;
}

OxDNATopology read_dna(const std::string &path) {
	auto in = open(path);
	std::size_t line_number = 0;
	auto fields = next_line(in, path, line_number, "the header");
	if(fields.size() < 2) {
		throw std::runtime_error(fmt::format("{}: the first line should contain the number of nucleotides and the number of strands", path));
	}
	auto N = to_int(fields[0], path, 1);

	OxDNATopology topology;
	topology.N = N;
	topology.types.resize(N);
	BondCollector bonds;
	for(long long i = 0; i < N; i++) {
		fields = next_line(in, path, line_number, "the nucleotides");
		if(fields.size() < 4) {
			throw std::runtime_error(fmt::format("{}, line {}: expected 'strand base n3 n5'", path, line_number));
		}
		topology.types[i] = fields[1];
		for(int k : { 2, 3 }) {
			auto neighbour = to_int(fields[k], path, line_number);
			if(neighbour < -1 || neighbour >= N) {
				throw std::runtime_error(fmt::format("{}, line {}: neighbour index {} is out of range", path, line_number, neighbour));
			}
			if(neighbour != -1) {
				bonds.add(i, neighbour);
			}
		}
	}
	topology.bonds = std::move(bonds.bonds);
	return topology;
}

OxDNATopology read_detailed_polymer(const std::string &path) {
	auto in = open(path);
	std::size_t line_number = 0;
	auto fields = next_line(in, path, line_number, "the header");
	if(fields.empty()) {
		throw std::runtime_error(fmt::format("{}: the first line should contain the number of particles", path));
	}
	auto N = to_int(fields[0], path, 1);

	OxDNATopology topology;
	topology.N = N;
	topology.types.resize(N);
	BondCollector bonds;
	for(long long i = 0; i < N; i++) {
		fields = next_line(in, path, line_number, "the particles");
		if(fields.size() != 3 && fields.size() != 4) {
			throw std::runtime_error(fmt::format("{}, line {}: expected 'index [chain] type n_bonds'", path, line_number));
		}
		if(to_int(fields[0], path, line_number) != i) {
			throw std::runtime_error(fmt::format("{}, line {}: expected the data of particle {}", path, line_number, i));
		}
		topology.types[i] = fields[fields.size() - 2];
		auto n_bonds = to_int(fields.back(), path, line_number);

		fields = next_line(in, path, line_number, "the bonded neighbours");
		if(static_cast<long long>(fields.size()) != n_bonds) {
			throw std::runtime_error(fmt::format("{}, line {}: expected {} bonded neighbours, found {}", path, line_number, n_bonds, fields.size()));
		}
		for(const auto &field : fields) {
			auto neighbour = to_int(field, path, line_number);
			if(neighbour < 0 || neighbour >= N) {
				throw std::runtime_error(fmt::format("{}, line {}: neighbour index {} is out of range", path, line_number, neighbour));
			}
			bonds.add(i, neighbour);
		}
	}
	topology.bonds = std::move(bonds.bonds);
	return topology;
}

OxDNATopology read_tsp(const std::string &path) {
	auto in = open(path);
	std::size_t line_number = 0;
	auto fields = next_line(in, path, line_number, "the header");
	if(fields.empty()) {
		throw std::runtime_error(fmt::format("{}: the first line should contain the number of stars", path));
	}
	auto n_stars = to_int(fields[0], path, 1);

	std::size_t N = 0;
	for(long long i = 0; i < n_stars; i++) {
		fields = next_line(in, path, line_number, "the stars");
		if(fields.size() < 2) {
			throw std::runtime_error(fmt::format("{}, line {}: expected 'n_arms n_monomers_per_arm ...'", path, line_number));
		}
		// each star has a central particle plus its arms
		N += 1 + to_int(fields[0], path, line_number) * to_int(fields[1], path, line_number);
	}

	OxDNATopology topology;
	topology.N = N;
	return topology;
}

} // namespace

OxDNATopology read_oxdna_topology(const std::string &path, const std::string &format) {
	if(format == "default") {
		return read_default(path);
	}
	if(format == "dna") {
		return read_dna(path);
	}
	if(format == "detailed_polymer") {
		return read_detailed_polymer(path);
	}
	if(format == "tsp") {
		return read_tsp(path);
	}
	throw std::invalid_argument(fmt::format("Unknown oxDNA topology format '{}' (use one of default, dna, detailed_polymer, tsp)", format));
}

} /* namespace ba */
