/*
 * RDF.cpp
 */

#include <baggianalysis/kernels/pairs.h>
#include <baggianalysis/observables/RDF.h>

#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <cmath>

namespace ba {

RDF::RDF(double bin_size, double r_max, std::vector<std::string> types_a, std::vector<std::string> types_b) :
				_requested_bin_size(bin_size),
				_requested_r_max(r_max),
				_types_a(std::move(types_a)),
				_types_b(std::move(types_b)) {
	if(!(bin_size > 0.)) {
		throw std::invalid_argument(fmt::format("The bin size must be positive (got {})", bin_size));
	}
	if(r_max < 0.) {
		throw std::invalid_argument(fmt::format("r_max cannot be negative (got {})", r_max));
	}
	if(_types_a.empty() && !_types_b.empty()) {
		throw std::invalid_argument("types_b can be given only together with types_a");
	}
	if(r_max > 0.) {
		_init_bins(r_max);
	}
}

void RDF::_init_bins(double r_max) {
	std::size_t n_bins = std::max<std::size_t>(1, static_cast<std::size_t>(std::floor(r_max / _requested_bin_size + 1e-9)));
	_r_max = r_max;
	_bin_size = r_max / n_bins;
	_accumulated.assign(n_bins, 0.);
}

void RDF::reset() {
	Accumulator::reset();
	if(_requested_r_max > 0.) {
		_init_bins(_requested_r_max);
	}
	else {
		_r_max = _bin_size = 0.;
		_accumulated.clear();
	}
}

void RDF::add(const Frame &frame) {
	if(!frame.box().is_set()) {
		throw std::invalid_argument("The RDF needs frames with a box");
	}
	if(_r_max == 0.) {
		const vec3 &lengths = frame.box().lengths();
		_init_bins(std::min({ lengths.x, lengths.y, lengths.z }) / 2.);
	}

	Selection a, b;
	if(!_types_a.empty()) {
		a = select_types(frame, _types_a);
		b = _types_b.empty() ? a : select_types(frame, _types_b);
	}
	auto histogram = _types_a.empty() ? pair_distance_histogram(frame, _r_max, _accumulated.size()) :
			pair_distance_histogram(frame, _r_max, _accumulated.size(), &a, &b);

	if(histogram.n_pairs <= 0.) {
		throw std::runtime_error(fmt::format("The RDF of the frame at time {} cannot be computed: no pairs of particles are selected", frame.time()));
	}

	// each pair contributes V / n_pairs, so that an ideal gas has g(r) = 1
	double factor = frame.box().volume() / histogram.n_pairs;
	for(std::size_t k = 0; k < _accumulated.size(); k++) {
		_accumulated[k] += histogram.counts[k] * factor;
	}
	_n_frames++;
}

RDFResult RDF::result() const {
	RDFResult result;
	for(std::size_t k = 0; k < _accumulated.size(); k++) {
		double r_low = k * _bin_size;
		double r_high = (k + 1) * _bin_size;
		double shell_volume = 4. / 3. * PI * (r_high * r_high * r_high - r_low * r_low * r_low);
		result.r.push_back(0.5 * (r_low + r_high));
		result.g.push_back((_n_frames > 0) ? _accumulated[k] / (_n_frames * shell_volume) : 0.);
	}
	return result;
}

} /* namespace ba */
