/*
 * reciprocal.cpp
 */

#include <baggianalysis/kernels/reciprocal.h>

#include <glm/geometric.hpp>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace ba {

WaveVectors::WaveVectors(const Box &box, double q_max, std::size_t max_vectors_per_shell, double shell_width, double q_min, uint64_t seed) :
				_box(box) {
	if(!box.is_set()) {
		throw std::invalid_argument("Wave vectors need a box");
	}
	if(!(q_max > 0.)) {
		throw std::invalid_argument(fmt::format("q_max must be positive (got {})", q_max));
	}
	if(max_vectors_per_shell == 0) {
		throw std::invalid_argument("max_vectors_per_shell must be positive");
	}

	vec3 delta_q = 2. * PI / box.lengths();
	int max_n[3];
	for(int d = 0; d < 3; d++) {
		max_n[d] = static_cast<int>(std::floor(q_max / delta_q[d]));
	}

	// generate the vectors, keeping only one of q and -q
	std::vector<vec3> all;
	double q_max_sqr = q_max * q_max;
	for(int nx = 0; nx <= max_n[0]; nx++) {
		for(int ny = -max_n[1]; ny <= max_n[1]; ny++) {
			for(int nz = -max_n[2]; nz <= max_n[2]; nz++) {
				if(nx == 0 && (ny < 0 || (ny == 0 && nz <= 0))) {
					continue;
				}
				vec3 q = delta_q * vec3(nx, ny, nz);
				if(glm::dot(q, q) <= q_max_sqr) {
					all.push_back(q);
				}
			}
		}
	}
	std::stable_sort(all.begin(), all.end(), [](const vec3 &a, const vec3 &b) {
		return glm::dot(a, a) < glm::dot(b, b);
	});

	// group them in shells
	std::vector<std::vector<vec3>> shells;
	std::vector<double> first_q;
	for(const auto &q : all) {
		double modulus = glm::length(q);
		if(shells.empty() || std::abs(modulus - first_q.back()) > shell_width) {
			shells.emplace_back();
			first_q.push_back(modulus);
		}
		shells.back().push_back(q);
	}

	std::mt19937_64 rng(seed);
	_offsets.push_back(0);
	for(std::size_t s = 0; s < shells.size(); s++) {
		if(first_q[s] < q_min) {
			continue;
		}
		auto &shell = shells[s];
		if(shell.size() > max_vectors_per_shell) {
			std::shuffle(shell.begin(), shell.end(), rng);
			shell.resize(max_vectors_per_shell);
		}

		double sum = 0.;
		for(const auto &q : shell) {
			sum += glm::length(q);
			_vectors.push_back(q);
		}
		_shell_q.push_back(sum / shell.size());
		_offsets.push_back(_vectors.size());
	}
}

std::vector<std::size_t> WaveVectors::shell_sizes() const {
	std::vector<std::size_t> sizes;
	for(std::size_t s = 0; s < n_shells(); s++) {
		sizes.push_back(_offsets[s + 1] - _offsets[s]);
	}
	return sizes;
}

std::vector<double> WaveVectors::average_over_shells(const std::vector<double> &per_vector) const {
	if(per_vector.size() != n_vectors()) {
		throw std::invalid_argument(fmt::format("Expected one value per wave vector ({}), got {}", n_vectors(), per_vector.size()));
	}
	std::vector<double> averages;
	for(std::size_t s = 0; s < n_shells(); s++) {
		double sum = 0.;
		for(std::size_t k = _offsets[s]; k < _offsets[s + 1]; k++) {
			sum += per_vector[k];
		}
		averages.push_back(sum / (_offsets[s + 1] - _offsets[s]));
	}
	return averages;
}

std::vector<std::complex<double>> density_modes(const Frame &frame, const std::vector<vec3> &q_vectors, const std::vector<double> *weights,
		const Selection *selection) {
	if(weights != nullptr && weights->size() != frame.N()) {
		throw std::invalid_argument(fmt::format("Expected one weight per particle ({}), got {}", frame.N(), weights->size()));
	}
	if(selection != nullptr) {
		check_selection(*selection, frame.N());
	}

	// gather the positions (and weights) of the particles that contribute, so that the inner loop is contiguous
	auto all_positions = frame.positions();
	std::vector<vec3> positions;
	std::vector<double> w;
	std::size_t n = (selection != nullptr) ? selection->size() : frame.N();
	positions.reserve(n);
	w.reserve(n);
	for(std::size_t k = 0; k < n; k++) {
		std::size_t i = (selection != nullptr) ? (*selection)[k] : k;
		positions.push_back(all_positions[i]);
		w.push_back((weights != nullptr) ? (*weights)[i] : 1.);
	}

	std::vector<std::complex<double>> modes(q_vectors.size());
	for(std::size_t m = 0; m < q_vectors.size(); m++) {
		const vec3 &q = q_vectors[m];
		double re = 0., im = 0.;
		for(std::size_t k = 0; k < n; k++) {
			double qr = glm::dot(q, positions[k]);
			re += w[k] * std::cos(qr);
			im += w[k] * std::sin(qr);
		}
		modes[m] = { re, im };
	}
	return modes;
}

} /* namespace ba */
