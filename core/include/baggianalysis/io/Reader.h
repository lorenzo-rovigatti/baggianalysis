/*
 * Reader.h
 *
 * The interface of trajectory readers: random access to the frames of one or more files.
 */

#ifndef BAGGIANALYSIS_IO_READER_H_
#define BAGGIANALYSIS_IO_READER_H_

#include "../data/Frame.h"
#include "../data/Topology.h"

#include <memory>
#include <optional>
#include <vector>

namespace ba {

class Reader {
public:
	virtual ~Reader() = default;

	/// The number of frames
	virtual std::size_t n_frames() = 0;

	/// Read the i-th frame. Each call returns a new Frame
	virtual std::shared_ptr<Frame> read_frame(std::size_t i) = 0;

	/// The step of each frame (empty for frames without one). The default implementation reads every frame
	virtual std::vector<std::optional<int64_t>> steps();

	/// The time of each frame. The default implementation reads every frame
	virtual std::vector<double> times();

	/// The topology shared by all frames, or nullptr
	virtual std::shared_ptr<const Topology> topology() {
		return nullptr;
	}

	/// The type map shared by all frames
	virtual std::shared_ptr<TypeMap> type_map() = 0;

	/// The time between two consecutive steps: frames that have a step get time = step * dt
	double dt() const {
		return _dt;
	}

protected:
	void _check_index(std::size_t i);

	double _dt = 1.;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_IO_READER_H_ */
