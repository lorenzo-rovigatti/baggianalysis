/*
 * Accumulator.h
 *
 * The interface of observables that are averaged over frames: frames are fed one at a time with add(), and the
 * average can be retrieved at any time with result().
 */

#ifndef BAGGIANALYSIS_OBSERVABLES_ACCUMULATOR_H_
#define BAGGIANALYSIS_OBSERVABLES_ACCUMULATOR_H_

#include "../data/Frame.h"

namespace ba {

class Accumulator {
public:
	virtual ~Accumulator() = default;

	/// Add the contribution of a frame
	virtual void add(const Frame &frame) = 0;

	/// Forget all the frames added so far
	virtual void reset() {
		_n_frames = 0;
	}

	/// The number of frames added since the last reset
	std::size_t n_frames() const {
		return _n_frames;
	}

protected:
	std::size_t _n_frames = 0;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_OBSERVABLES_ACCUMULATOR_H_ */
