/*
 * Trajectory.h
 *
 * Random access to the frames of a Reader, with optional per-frame transforms and in-memory caching.
 */

#ifndef BAGGIANALYSIS_IO_TRAJECTORY_H_
#define BAGGIANALYSIS_IO_TRAJECTORY_H_

#include "Reader.h"

#include <functional>
#include <memory>
#include <vector>

namespace ba {

/// A function applied to every frame when it is read. It can modify the frame in place and return it, or return a new one
using Transform = std::function<std::shared_ptr<Frame>(std::shared_ptr<Frame>)>;

class Trajectory {
public:
	explicit Trajectory(std::shared_ptr<Reader> reader);

	/// The number of frames
	std::size_t size() {
		return _reader->n_frames();
	}

	/**
	 * @brief The i-th frame, with all transforms applied.
	 *
	 * If the trajectory has been loaded, the cached frame itself is returned: changes made to it persist. Otherwise
	 * every call reads the frame again and returns a new object.
	 */
	std::shared_ptr<Frame> frame(std::size_t i);

	/// Add a transform, applied after the ones already added. Clears the cache, if the trajectory was loaded
	void add_transform(Transform transform);

	std::vector<std::optional<int64_t>> steps() {
		return _reader->steps();
	}

	std::vector<double> times() {
		return _reader->times();
	}

	/// Read all frames (applying the transforms) and keep them in memory
	void load();

	/// Free the frames kept in memory
	void unload();

	bool is_loaded() const {
		return _loaded;
	}

	std::shared_ptr<const Topology> topology() {
		return _reader->topology();
	}

	std::shared_ptr<TypeMap> type_map() {
		return _reader->type_map();
	}

	const std::shared_ptr<Reader> &reader() const {
		return _reader;
	}

private:
	std::shared_ptr<Frame> _read(std::size_t i);

	std::shared_ptr<Reader> _reader;
	std::vector<Transform> _transforms;
	std::vector<std::shared_ptr<Frame>> _cache;
	bool _loaded = false;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_IO_TRAJECTORY_H_ */
