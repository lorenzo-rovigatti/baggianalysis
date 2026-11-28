/*
 * OxDNAReader.h
 *
 * Reader for oxDNA configuration and trajectory files.
 */

#ifndef BAGGIANALYSIS_IO_OXDNAREADER_H_
#define BAGGIANALYSIS_IO_OXDNAREADER_H_

#include "OxDNATopology.h"
#include "Reader.h"

#include <ios>
#include <string>
#include <vector>

namespace ba {

/**
 * @brief Reads frames from oxDNA files.
 *
 * Each file can contain one or more frames. A frame is a header ("t = step", "b = Lx Ly Lz", "E = Etot U K")
 * followed by one line per particle with 3 (position), 9 (position, a1, a3) or 15 (position, a1, a3, velocity,
 * angular velocity) columns.
 *
 * The files are scanned once when the reader is built, to find where each frame starts, so that any frame can then
 * be read directly. Frames get:
 *   - positions, and orientations (if the file has at least 9 columns), with orientations[i] = (a1, a3 x a1, a3)
 *     orthonormalised
 *   - velocities and angular_velocities, if the file has 15 columns
 *   - the step, if the "t" line contains an integer, and time = step * dt (otherwise time is the value on the line)
 *   - the box
 *   - attributes energy_total, energy_potential and energy_kinetic, read from the "E" line
 *   - types and bonds from the topology file, if one is given (otherwise all particles have type "0")
 */
class OxDNAReader : public Reader {
public:
	/**
	 * @param files the files to read, in order
	 * @param topology_file an optional topology file (empty string for none)
	 * @param topology_format the format of the topology file (see read_oxdna_topology)
	 * @param dt the time between two consecutive steps
	 */
	OxDNAReader(std::vector<std::string> files, const std::string &topology_file = "", const std::string &topology_format = "default", double dt = 1.);

	std::size_t n_frames() override {
		return _index.size();
	}

	std::shared_ptr<Frame> read_frame(std::size_t i) override;

	std::vector<std::optional<int64_t>> steps() override;
	std::vector<double> times() override;

	std::shared_ptr<const Topology> topology() override {
		return _topology;
	}

	std::shared_ptr<TypeMap> type_map() override {
		return _type_map;
	}

	const std::vector<std::string> &files() const {
		return _files;
	}

private:
	struct FrameLocation {
		std::size_t file;
		std::streamoff start;
		std::streamoff end;
		std::optional<int64_t> step;
		double time;
	};

	void _index_file(std::size_t file_idx);

	std::vector<std::string> _files;
	std::vector<FrameLocation> _index;
	std::shared_ptr<TypeMap> _type_map;
	std::shared_ptr<const Topology> _topology;
	std::optional<std::size_t> _N;
	std::vector<int32_t> _type_ids;
};

} /* namespace ba */

#endif /* BAGGIANALYSIS_IO_OXDNAREADER_H_ */
