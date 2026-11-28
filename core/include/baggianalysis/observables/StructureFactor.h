/*
 * StructureFactor.h
 *
 * The static structure factor S(q), averaged over frames.
 */

#ifndef BAGGIANALYSIS_OBSERVABLES_STRUCTUREFACTOR_H_
#define BAGGIANALYSIS_OBSERVABLES_STRUCTUREFACTOR_H_

#include "../kernels/reciprocal.h"
#include "Accumulator.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ba {

struct StructureFactorResult {
	/// The mean modulus of each shell of wave vectors
	std::vector<double> q;
	std::vector<double> S;
	/// The number of frames that contributed to each q
	std::vector<std::size_t> n_frames;
};

/**
 * @brief The structure factor S(q) = <|rho(q)|^2> / N.
 *
 * rho(q) = sum_j w_j exp(i q . r_j) is computed for the wave vectors of each shell (see WaveVectors), averaged over the
 * vectors of the shell and then over frames. The sum runs over all particles, or over those with the given types; N
 * is the number of particles in the sum. Weights (e.g. scattering lengths) are read from a float64 per-particle
 * property; by default all weights are 1.
 *
 * Wave vectors are generated from the box of the first frame and generated again whenever the box changes. Values
 * are averaged separately for each q, so a trajectory with a changing box gives the values of all the q's it samples.
 */
class StructureFactor : public Accumulator {
public:
	StructureFactor(double q_max, std::size_t max_vectors_per_shell = 20, double shell_width = 0.01, double q_min = 0., std::vector<std::string> types = {},
			std::string weights = "", uint64_t seed = 42);

	void add(const Frame &frame) override;
	void reset() override;

	StructureFactorResult result() const;

	/// The wave vectors used for the last frame (nullptr before the first frame is added)
	std::shared_ptr<const WaveVectors> wave_vectors() const {
		return _wave_vectors;
	}

private:
	double _q_max;
	std::size_t _max_vectors_per_shell;
	double _shell_width;
	double _q_min;
	std::vector<std::string> _types;
	std::string _weights;
	uint64_t _seed;

	std::shared_ptr<const WaveVectors> _wave_vectors;
	/// q -> (sum of S(q), number of frames)
	std::map<double, std::pair<double, std::size_t>> _accumulated;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_OBSERVABLES_STRUCTUREFACTOR_H_ */
