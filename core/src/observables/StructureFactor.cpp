/*
 * StructureFactor.cpp
 */

#include <baggianalysis/observables/StructureFactor.h>

#include <spdlog/fmt/fmt.h>

#include <complex>

namespace ba {

StructureFactor::StructureFactor(double q_max, std::size_t max_vectors_per_shell, double shell_width, double q_min, std::vector<std::string> types,
		std::string weights, uint64_t seed) :
				_q_max(q_max),
				_max_vectors_per_shell(max_vectors_per_shell),
				_shell_width(shell_width),
				_q_min(q_min),
				_types(std::move(types)),
				_weights(std::move(weights)),
				_seed(seed) {
	if(!(q_max > 0.)) {
		throw std::invalid_argument(fmt::format("q_max must be positive (got {})", q_max));
	}
	if(max_vectors_per_shell == 0) {
		throw std::invalid_argument("max_vectors_per_shell must be positive");
	}
}

void StructureFactor::reset() {
	Accumulator::reset();
	_wave_vectors = nullptr;
	_accumulated.clear();
}

void StructureFactor::add(const Frame &frame) {
	if(_wave_vectors == nullptr || _wave_vectors->box() != frame.box()) {
		_wave_vectors = std::make_shared<WaveVectors>(frame.box(), _q_max, _max_vectors_per_shell, _shell_width, _q_min, _seed);
	}

	Selection selection;
	if(!_types.empty()) {
		selection = select_types(frame, _types);
	}
	std::size_t N = _types.empty() ? frame.N() : selection.size();
	if(N == 0) {
		throw std::runtime_error(fmt::format("The structure factor of the frame at time {} cannot be computed: no particles are selected", frame.time()));
	}

	std::vector<double> weights;
	if(!_weights.empty()) {
		auto property = frame.property(_weights);
		if(property->dtype() != DType::FLOAT64 || property->row_size() != 1) {
			throw std::invalid_argument(fmt::format("The weights property '{}' must be float64 with one value per particle", _weights));
		}
		weights.assign(property->data<double>(), property->data<double>() + frame.N());
	}

	auto modes = density_modes(frame, _wave_vectors->vectors(), _weights.empty() ? nullptr : &weights, _types.empty() ? nullptr : &selection);
	std::vector<double> per_vector(modes.size());
	for(std::size_t m = 0; m < modes.size(); m++) {
		per_vector[m] = std::norm(modes[m]) / N;
	}

	auto per_shell = _wave_vectors->average_over_shells(per_vector);
	for(std::size_t s = 0; s < per_shell.size(); s++) {
		auto &entry = _accumulated[_wave_vectors->shell_q()[s]];
		entry.first += per_shell[s];
		entry.second++;
	}
	_n_frames++;
}

StructureFactorResult StructureFactor::result() const {
	StructureFactorResult result;
	for(const auto &pair : _accumulated) {
		result.q.push_back(pair.first);
		result.S.push_back(pair.second.first / pair.second.second);
		result.n_frames.push_back(pair.second.second);
	}
	return result;
}

} /* namespace ba */
