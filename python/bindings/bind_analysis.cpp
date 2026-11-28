/*
 * bind_analysis.cpp
 *
 * Kernels and observables.
 */

#include "numpy_utils.h"

#include <baggianalysis/kernels/pairs.h>
#include <baggianalysis/kernels/reciprocal.h>
#include <baggianalysis/observables/RDF.h>
#include <baggianalysis/observables/StructureFactor.h>

#include <nanobind/stl/filesystem.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/shared_ptr.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <spdlog/fmt/fmt.h>

#include <filesystem>
#include <fstream>

using namespace nb::literals;

namespace ba::python {

namespace {

template<typename T>
nb::object copy_array(const std::vector<T> &values) {
	return owning_array(std::vector<T>(values), { values.size() });
}

/// Write columns of numbers to a text file
void save_columns(const std::filesystem::path &path, const std::string &header, const std::vector<const std::vector<double> *> &columns) {
	std::ofstream out(path);
	if(!out.good()) {
		throw std::runtime_error(fmt::format("Cannot open '{}' for writing", path.string()));
	}
	out << "# " << header << "\n";
	out.precision(12);
	for(std::size_t row = 0; row < columns.front()->size(); row++) {
		for(std::size_t c = 0; c < columns.size(); c++) {
			out << (c > 0 ? " " : "") << (*columns[c])[row];
		}
		out << "\n";
	}
}

std::vector<std::string> names_or_empty(const std::optional<std::vector<std::string>> &names) {
	return names.value_or(std::vector<std::string> {});
}

} // namespace

void bind_analysis(nb::module_ &m) {
	// neighbours and pair histograms

	nb::class_<NeighbourList>(m, "NeighbourList", "All the pairs of particles closer than a cutoff.")
		.def_prop_ro("pairs", [](const NeighbourList &l) {
				std::vector<int64_t> flat;
				for(const auto &pair : l.pairs) {
					flat.insert(flat.end(), pair.begin(), pair.end());
				}
				return owning_array(std::move(flat), { l.size(), 2 });
			}, "The pairs (i, j), with i < j, sorted: an (M, 2) array of particle indices.")
		.def_prop_ro("distances", [](const NeighbourList &l) { return copy_array(l.distances); }, "The distance of each pair.")
		.def_prop_ro("vectors", [](const NeighbourList &l) { return owning_array(std::vector<vec3>(l.vectors)); },
				"r_j - r_i for each pair (minimum image), as an (M, 3) array.")
		.def("__len__", &NeighbourList::size);

	m.def("neighbour_list", [](const Frame &frame, double cutoff, nb::handle selection) {
			auto sel = optional_selection(selection, frame.N());
			return neighbour_list(frame, cutoff, sel ? &*sel : nullptr);
		}, "frame"_a, "cutoff"_a, "selection"_a.none() = nb::none(), R"doc(
All the pairs of particles closer than ``cutoff``, which cannot exceed half the smallest box side. If a selection
(indices or a boolean mask) is given, only pairs of selected particles are considered.
)doc");

	nb::class_<PairHistogram>(m, "PairHistogram", "The histogram of the distances between pairs of particles.")
		.def_prop_ro("counts", [](const PairHistogram &h) {
				std::vector<int64_t> counts(h.counts.begin(), h.counts.end());
				return owning_array(std::move(counts), { h.counts.size() });
			}, "The number of pairs in each bin.")
		.def_prop_ro("edges", [](const PairHistogram &h) { return copy_array(h.edges); }, "The bin edges (n_bins + 1 values).")
		.def_ro("n_pairs", &PairHistogram::n_pairs, "The number of pairs that were considered, at any distance.");

	m.def("pair_distance_histogram", [](const Frame &frame, double r_max, std::size_t n_bins, nb::handle a, nb::handle b) {
			auto sel_a = optional_selection(a, frame.N());
			auto sel_b = optional_selection(b, frame.N());
			return pair_distance_histogram(frame, r_max, n_bins, sel_a ? &*sel_a : nullptr, sel_b ? &*sel_b : nullptr);
		}, "frame"_a, "r_max"_a, "n_bins"_a, "a"_a.none() = nb::none(), "b"_a.none() = nb::none(), R"doc(
The histogram of pair distances up to ``r_max``, which cannot exceed half the smallest box side.

Without selections every pair of particles is counted once. With selections ``a`` and ``b`` (indices or boolean
masks), a pair is counted once if one of its particles is in ``a`` and the other in ``b``. If only ``a`` is given,
``b = a``.
)doc");

	// reciprocal space

	nb::class_<WaveVectors>(m, "WaveVectors", R"doc(
The wave vectors compatible with a box, grouped in shells of (almost) equal modulus.

Vectors are q = 2 pi (nx / Lx, ny / Ly, nz / Lz), with |q| <= q_max, and only one of q and -q is kept. They are sorted
by modulus and grouped: a new shell starts whenever a vector is longer than the first vector of the current shell by
more than ``shell_width``. Shells that start below ``q_min`` are discarded, and shells with more than
``max_vectors_per_shell`` vectors keep a random (but reproducible, given the seed) subset of them.
)doc")
		.def(nb::init<const Box &, double, std::size_t, double, double, uint64_t>(), "box"_a, "q_max"_a, "max_vectors_per_shell"_a = 20,
				"shell_width"_a = 0.01, "q_min"_a = 0., "seed"_a = 42)
		.def_prop_ro("vectors", [](const WaveVectors &w) { return owning_array(std::vector<vec3>(w.vectors())); },
				"All the vectors, shell after shell, as an (M, 3) array.")
		.def_prop_ro("shell_offsets", [](const WaveVectors &w) {
				std::vector<int64_t> offsets(w.shell_offsets().begin(), w.shell_offsets().end());
				return owning_array(std::move(offsets), { w.shell_offsets().size() });
			}, "Shell k contains vectors[shell_offsets[k]:shell_offsets[k + 1]].")
		.def_prop_ro("shell_q", [](const WaveVectors &w) { return copy_array(w.shell_q()); }, "The mean modulus of the vectors of each shell.")
		.def_prop_ro("shell_sizes", [](const WaveVectors &w) {
				auto sizes = w.shell_sizes();
				std::vector<int64_t> values(sizes.begin(), sizes.end());
				return owning_array(std::move(values), { sizes.size() });
			}, "The number of vectors of each shell.")
		.def_prop_ro("n_shells", &WaveVectors::n_shells)
		.def_prop_ro("n_vectors", &WaveVectors::n_vectors)
		.def("average_over_shells", [](const WaveVectors &w, nb::handle values) {
				return copy_array(w.average_over_shells(doubles_from_array(values, w.n_vectors(), "values")));
			}, "values"_a, "The average, over the vectors of each shell, of a per-vector quantity.");

	m.def("density_modes", [](const Frame &frame, nb::handle q_vectors, nb::handle weights, nb::handle selection) {
			auto vectors = vectors_from_array(q_vectors);
			std::optional<std::vector<double>> w;
			if(!weights.is_none()) {
				w = doubles_from_array(weights, frame.N(), "weights");
			}
			auto sel = optional_selection(selection, frame.N());
			auto modes = density_modes(frame, vectors, w ? &*w : nullptr, sel ? &*sel : nullptr);
			std::size_t n = modes.size();
			return owning_array(std::move(modes), { n });
		}, "frame"_a, "q_vectors"_a, "weights"_a.none() = nb::none(), "selection"_a.none() = nb::none(), R"doc(
The density modes rho(q) = sum_j w_j exp(i q . r_j), as a complex array with one value per wave vector.

Parameters
----------
frame : Frame
q_vectors : array_like
    An (M, 3) array of wave vectors (e.g. :attr:`WaveVectors.vectors`).
weights : array_like, optional
    One weight per particle. By default all weights are 1.
selection : array_like, optional
    The particles to include (indices or a boolean mask). By default all particles are included.
)doc");

	// observables

	nb::class_<RDFResult>(m, "RDFResult", "The result of an :class:`RDF` computation.")
		.def_prop_ro("r", [](const RDFResult &r) { return copy_array(r.r); }, "The centre of each bin.")
		.def_prop_ro("g", [](const RDFResult &r) { return copy_array(r.g); }, "g(r) in each bin.")
		.def("save", [](const RDFResult &r, const std::filesystem::path &path) {
				save_columns(path, "r g(r)", { &r.r, &r.g });
			}, "path"_a, "Write r and g(r) to a two-column text file.");

	nb::class_<RDF>(m, "RDF", R"doc(
The radial distribution function g(r), averaged over the frames passed to :meth:`add`.

For each frame, pair distances are histogrammed and normalised by the number of pairs and by the box volume, so that
an ideal gas has g(r) = 1. Each bin is divided by the exact volume of its spherical shell.
)doc")
		.def("__init__", [](RDF *rdf, double bin_size, std::optional<double> r_max, std::optional<std::vector<std::string>> types_a,
						std::optional<std::vector<std::string>> types_b) {
				new (rdf) RDF(bin_size, r_max.value_or(0.), names_or_empty(types_a), names_or_empty(types_b));
			}, "bin_size"_a, "r_max"_a.none() = nb::none(), "types_a"_a.none() = nb::none(), "types_b"_a.none() = nb::none(), R"doc(
Parameters
----------
bin_size : float
    The approximate bin width: it is adjusted so that r_max is a multiple of it.
r_max : float, optional
    The largest distance. By default, half the smallest box side of the first frame. It cannot exceed half the
    smallest box side of any frame.
types_a, types_b : list of str, optional
    Compute a partial g(r): a pair contributes if one of its particles has one of ``types_a`` and the other one of
    ``types_b``. If only ``types_a`` is given, ``types_b = types_a``.
)doc")
		.def("add", &RDF::add, "frame"_a, "Add the contribution of a frame.")
		.def("reset", &RDF::reset, "Forget all the frames added so far.")
		.def("result", &RDF::result, "The average over the frames added so far.")
		.def_prop_ro("n_frames", &RDF::n_frames)
		.def_prop_ro("r_max", &RDF::r_max, "The largest distance (0 until it is set by the first frame).")
		.def_prop_ro("bin_size", &RDF::bin_size, "The bin width (0 until it is set by the first frame).");

	nb::class_<StructureFactorResult>(m, "StructureFactorResult", "The result of a :class:`StructureFactor` computation.")
		.def_prop_ro("q", [](const StructureFactorResult &r) { return copy_array(r.q); }, "The mean modulus of each shell of wave vectors.")
		.def_prop_ro("S", [](const StructureFactorResult &r) { return copy_array(r.S); }, "S(q) for each shell.")
		.def_prop_ro("n_frames", [](const StructureFactorResult &r) {
				std::vector<int64_t> values(r.n_frames.begin(), r.n_frames.end());
				return owning_array(std::move(values), { r.n_frames.size() });
			}, "The number of frames that contributed to each q.")
		.def("save", [](const StructureFactorResult &r, const std::filesystem::path &path) {
				save_columns(path, "q S(q)", { &r.q, &r.S });
			}, "path"_a, "Write q and S(q) to a two-column text file.");

	nb::class_<StructureFactor>(m, "StructureFactor", R"doc(
The structure factor S(q) = <|rho(q)|^2> / N, averaged over the vectors of each shell (see :class:`WaveVectors`) and
over the frames passed to :meth:`add`.

Wave vectors are generated from the box of the first frame, and again whenever the box changes. Values are averaged
separately for each q.
)doc")
		.def("__init__", [](StructureFactor *sq, double q_max, std::size_t max_vectors_per_shell, double shell_width, double q_min,
						std::optional<std::vector<std::string>> types, std::optional<std::string> weights, uint64_t seed) {
				new (sq) StructureFactor(q_max, max_vectors_per_shell, shell_width, q_min, names_or_empty(types), weights.value_or(""), seed);
			}, "q_max"_a, "max_vectors_per_shell"_a = 20, "shell_width"_a = 0.01, "q_min"_a = 0., "types"_a.none() = nb::none(),
			"weights"_a.none() = nb::none(), "seed"_a = 42, R"doc(
Parameters
----------
q_max : float
    The largest wave vector modulus.
max_vectors_per_shell : int
    Shells with more vectors keep a random subset of this size.
shell_width : float
    Vectors whose moduli differ by less than this are grouped in the same shell.
q_min : float
    Shells below this modulus are discarded.
types : list of str, optional
    Include only the particles with these types. N is then the number of included particles.
weights : str, optional
    The name of a float64 per-particle property to use as weights (e.g. scattering lengths). By default all weights
    are 1.
seed : int
    The seed used to choose the vectors of large shells.
)doc")
		.def("add", &StructureFactor::add, "frame"_a, "Add the contribution of a frame.")
		.def("reset", &StructureFactor::reset, "Forget all the frames added so far.")
		.def("result", &StructureFactor::result, "The average over the frames added so far.")
		.def_prop_ro("n_frames", &StructureFactor::n_frames)
		.def_prop_ro("wave_vectors", [](const StructureFactor &sq) { return std::const_pointer_cast<WaveVectors>(sq.wave_vectors()); },
				"The wave vectors used for the last frame (None before the first frame).");
}

} // namespace ba::python
