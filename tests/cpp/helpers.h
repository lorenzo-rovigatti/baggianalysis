/*
 * helpers.h
 *
 * Utilities shared by the C++ tests.
 */

#ifndef BAGGIANALYSIS_TESTS_HELPERS_H_
#define BAGGIANALYSIS_TESTS_HELPERS_H_

#include <baggianalysis/data/Frame.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>

namespace test {

/// A frame with N particles placed uniformly at random in a cubic box of side L
inline std::shared_ptr<ba::Frame> random_frame(std::size_t N, double L, uint64_t seed = 1) {
	auto frame = std::make_shared<ba::Frame>(N);
	frame->set_box(ba::Box::orthorhombic(ba::vec3(L)));
	std::mt19937_64 rng(seed);
	std::uniform_real_distribution<double> uniform(0., L);
	for(auto &p : frame->positions()) {
		p = ba::vec3(uniform(rng), uniform(rng), uniform(rng));
	}
	return frame;
}

/// A simple cubic lattice with n^3 sites and lattice spacing a
inline std::shared_ptr<ba::Frame> cubic_lattice(int n, double a) {
	auto frame = std::make_shared<ba::Frame>(n * n * n);
	frame->set_box(ba::Box::orthorhombic(ba::vec3(n * a)));
	auto positions = frame->positions();
	std::size_t i = 0;
	for(int x = 0; x < n; x++) {
		for(int y = 0; y < n; y++) {
			for(int z = 0; z < n; z++) {
				positions[i++] = ba::vec3(x, y, z) * a;
			}
		}
	}
	return frame;
}

/// A file in the temporary directory, removed when the object is destroyed
class TempFile {
public:
	explicit TempFile(const std::string &name, const std::string &contents) :
					_path(std::filesystem::temp_directory_path() / ("ba_core_tests_" + name)) {
		std::ofstream out(_path);
		out << contents;
	}

	~TempFile() {
		std::filesystem::remove(_path);
	}

	std::string path() const {
		return _path.string();
	}

private:
	std::filesystem::path _path;
};

} // namespace test

#endif /* BAGGIANALYSIS_TESTS_HELPERS_H_ */
