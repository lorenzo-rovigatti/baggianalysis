/*
 * RDF.h
 *
 * The radial distribution function g(r), averaged over frames.
 */

#ifndef BAGGIANALYSIS_OBSERVABLES_RDF_H_
#define BAGGIANALYSIS_OBSERVABLES_RDF_H_

#include "Accumulator.h"

#include <string>
#include <vector>

namespace ba {

struct RDFResult {
	/// The centre of each bin
	std::vector<double> r;
	std::vector<double> g;
};

/**
 * @brief The radial distribution function.
 *
 * For each frame, the histogram of pair distances is normalised by the number of pairs and by the box volume, so that
 * g(r) tends to 1 for an ideal gas. Bins are normalised by the exact volume of the corresponding spherical shell.
 *
 * Partial g(r)'s are computed by giving the types of the two groups of particles: a pair contributes if one of its
 * particles has one of types_a and the other one of types_b. If only types_a is given, types_b = types_a.
 */
class RDF : public Accumulator {
public:
	/**
	 * @param bin_size the (approximate) width of the bins. It is adjusted so that r_max is a multiple of it
	 * @param r_max the largest distance. If zero, half the smallest box side of the first frame is used. It cannot
	 *        exceed half the smallest box side of any frame
	 */
	RDF(double bin_size, double r_max = 0., std::vector<std::string> types_a = {}, std::vector<std::string> types_b = {});

	void add(const Frame &frame) override;
	void reset() override;

	RDFResult result() const;

	double r_max() const {
		return _r_max;
	}

	double bin_size() const {
		return _bin_size;
	}

private:
	void _init_bins(double r_max);

	double _requested_bin_size;
	double _requested_r_max;
	double _r_max = 0.;
	double _bin_size = 0.;
	std::vector<std::string> _types_a, _types_b;
	std::vector<double> _accumulated;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_OBSERVABLES_RDF_H_ */
