/*
 * bind_io.cpp
 *
 * Readers and Trajectory.
 */

#include "numpy_utils.h"

#include <baggianalysis/io/OxDNAReader.h>
#include <baggianalysis/io/Trajectory.h>

#include <nanobind/stl/function.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/shared_ptr.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>
#include <nanobind/trampoline.h>

using namespace nb::literals;

namespace ba::python {

namespace {

/// Lets Python classes implement readers
class PyReader : public Reader {
public:
	NB_TRAMPOLINE(Reader, 5);

	std::size_t n_frames() override {
		NB_OVERRIDE_PURE(n_frames);
	}

	std::shared_ptr<Frame> read_frame(std::size_t i) override {
		NB_OVERRIDE_PURE(read_frame, i);
	}

	std::vector<std::optional<int64_t>> steps() override {
		NB_OVERRIDE(steps);
	}

	std::vector<double> times() override {
		NB_OVERRIDE(times);
	}

	std::shared_ptr<TypeMap> type_map() override {
		NB_OVERRIDE_PURE(type_map);
	}
};

nb::object times_array(std::vector<double> &&times) {
	std::size_t n = times.size();
	return owning_array(std::move(times), { n });
}

/// The steps as an int64 array, or None if any frame has no step
nb::object steps_array(const std::vector<std::optional<int64_t>> &steps) {
	std::vector<int64_t> values;
	for(const auto &step : steps) {
		if(!step.has_value()) {
			return nb::none();
		}
		values.push_back(*step);
	}
	std::size_t n = values.size();
	return owning_array(std::move(values), { n });
}

} // namespace

void bind_io(nb::module_ &m) {
	nb::class_<Reader, PyReader>(m, "Reader", R"doc(
The interface of trajectory readers. Subclass it in Python to read formats that baggianalysis does not support:
implement ``n_frames()``, ``read_frame(i)`` (which must return a new :class:`Frame`) and ``type_map()`` (the
:class:`TypeMap` shared by all frames). ``steps()`` and ``times()`` can be overridden too; by default they read every
frame.
)doc")
		.def(nb::init<>())
		.def("n_frames", &Reader::n_frames, "The number of frames.")
		.def("read_frame", &Reader::read_frame, "i"_a, "Read the i-th frame.")
		.def("steps", &Reader::steps, "The step of each frame (None for frames without one).")
		.def("times", &Reader::times, "The time of each frame.")
		.def("type_map", &Reader::type_map, "The type map shared by all frames.")
		.def("topology", [](Reader &r) { return std::const_pointer_cast<Topology>(r.topology()); }, "The topology shared by all frames, or None.")
		.def_prop_ro("dt", &Reader::dt, "The time between consecutive steps.");

	nb::class_<OxDNAReader, Reader>(m, "OxDNAReader", R"doc(
Reads oxDNA configuration and trajectory files.

Each file can contain one or more frames. The files are scanned when the reader is built, so that any frame can then
be read directly. Frames contain positions and, depending on the number of columns, orientations (a1, a3 x a1, a3),
velocities and angular velocities. Their attributes contain the energies of the "E" line (energy_total,
energy_potential, energy_kinetic).
)doc")
		.def(nb::init<std::vector<std::string>, const std::string &, const std::string &, double>(), "files"_a, "topology"_a = "",
				"topology_format"_a = "default", "dt"_a = 1., R"doc(
Parameters
----------
files : list of str
    The files to read, in order.
topology : str, optional
    A topology file, which sets particle types and bonds.
topology_format : str
    "default", "dna", "detailed_polymer" or "tsp".
dt : float
    The time between two consecutive steps: frames get ``time = step * dt``.
)doc")
		.def_prop_ro("files", &OxDNAReader::files);

	nb::class_<Trajectory>(m, "CoreTrajectory", R"doc(
The compiled part of :class:`Trajectory`: random access to the frames of a reader, with transforms and caching. Use
:func:`open` or :class:`Trajectory` instead.
)doc")
		.def(nb::init<std::shared_ptr<Reader>>(), "reader"_a)
		.def("__len__", &Trajectory::size)
		.def("frame", &Trajectory::frame, "i"_a)
		.def("add_transform", &Trajectory::add_transform, "transform"_a)
		.def("times", [](Trajectory &t) { return times_array(t.times()); })
		.def("steps", [](Trajectory &t) { return steps_array(t.steps()); })
		.def("load", &Trajectory::load)
		.def("unload", &Trajectory::unload)
		.def_prop_ro("is_loaded", &Trajectory::is_loaded)
		.def_prop_ro("topology", [](Trajectory &t) { return std::const_pointer_cast<Topology>(t.topology()); })
		.def_prop_ro("type_map", &Trajectory::type_map)
		.def_prop_ro("reader", &Trajectory::reader);
}

} // namespace ba::python
