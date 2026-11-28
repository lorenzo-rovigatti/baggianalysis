/*
 * bind_topology.cpp
 *
 * Topology and Builder.
 */

#include "numpy_utils.h"

#include <baggianalysis/data/Builder.h>
#include <baggianalysis/data/Topology.h>

#include <nanobind/stl/optional.h>
#include <nanobind/stl/shared_ptr.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <spdlog/fmt/fmt.h>

#include <list>

using namespace nb::literals;

namespace ba::python {

namespace {

/// Build a LinkList from an (M, K) array of particle indices and an optional sequence of M type names
template<std::size_t K>
LinkList<K> links_from_python(nb::handle particles, nb::handle types, const char *kind) {
	LinkList<K> links;
	if(particles.is_none()) {
		if(!types.is_none()) {
			throw nb::value_error(fmt::format("{} types were given, but no {}s", kind, kind).c_str());
		}
		return links;
	}

	nb::object array = as_contiguous(particles, "int64");
	auto shape = array_shape(array);
	bool empty = shape.size() == 1 && shape[0] == 0;
	if(!empty && (shape.size() != 2 || shape[1] != K)) {
		throw nb::value_error(fmt::format("{}s must be given as an array of shape (M, {})", kind, K).c_str());
	}

	if(!empty) {
		auto data = nb::cast<nb::ndarray<const int64_t, nb::c_contig, nb::device::cpu>>(array).data();
		links.particles.resize(shape[0]);
		std::copy_n(data, shape[0] * K, links.particles.front().data());
	}

	if(!types.is_none()) {
		for(auto name : types) {
			links.types.push_back(links.type_map.add(nb::cast<std::string>(name)));
		}
		if(links.types.size() != links.size()) {
			throw nb::value_error(fmt::format("There are {} {}s but {} {} types", links.size(), kind, links.types.size(), kind).c_str());
		}
	}

	return links;
}

template<std::size_t K>
nb::ndarray<nb::numpy, const int64_t> links_view(const LinkList<K> &links) {
	std::size_t shape[2] = { links.size(), K };
	return nb::ndarray<nb::numpy, const int64_t>(links.particles.empty() ? nullptr : links.particles.front().data(), 2, shape, nb::handle());
}

template<std::size_t K>
nb::ndarray<nb::numpy, const int32_t> link_types_view(const LinkList<K> &links) {
	std::size_t shape[1] = { links.size() };
	return nb::ndarray<nb::numpy, const int32_t>(links.types.data(), 1, shape, nb::handle());
}

/// Add the read-only properties that describe one kind of link (e.g. "bond")
template<std::size_t K, typename Getter>
void def_links(nb::class_<Topology> &cl, const std::string &kind, Getter getter) {
	static std::list<std::string> docstrings;

	docstrings.push_back(fmt::format("The {}s: a read-only (M, {}) array of particle (row) indices.", kind, K));
	cl.def_prop_ro((kind + "s").c_str(), [getter](const Topology &self) { return links_view<K>(getter(self)); }, nb::rv_policy::reference_internal,
			docstrings.back().c_str());

	docstrings.push_back(fmt::format("The type id of each {}: a read-only (M,) array of indices into {}_type_names.", kind, kind));
	cl.def_prop_ro((kind + "_types").c_str(), [getter](const Topology &self) { return link_types_view<K>(getter(self)); }, nb::rv_policy::reference_internal,
			docstrings.back().c_str());

	docstrings.push_back(fmt::format("The names of the {} types, sorted by id.", kind));
	cl.def_prop_ro((kind + "_type_names").c_str(), [getter](const Topology &self) { return getter(self).type_map.names(); }, docstrings.back().c_str());
}

} // namespace

void bind_topology(nb::module_ &m) {
	auto topology = nb::class_<Topology>(m, "Topology", R"doc(
The connectivity of a system: bonds, angles, dihedrals and impropers, given as particle (row) indices.

Topologies are immutable and are shared by all the frames of a trajectory: use :class:`Builder` to change them.
)doc");

	topology
		.def("__init__", [](Topology *t, std::size_t n_particles, nb::handle bonds, nb::handle bond_types, nb::handle angles, nb::handle angle_types,
						nb::handle dihedrals, nb::handle dihedral_types, nb::handle impropers, nb::handle improper_types) {
				new (t) Topology(n_particles,
						links_from_python<2>(bonds, bond_types, "bond"),
						links_from_python<3>(angles, angle_types, "angle"),
						links_from_python<4>(dihedrals, dihedral_types, "dihedral"),
						links_from_python<4>(impropers, improper_types, "improper"));
			}, "n_particles"_a, "bonds"_a.none() = nb::none(), "bond_types"_a.none() = nb::none(), "angles"_a.none() = nb::none(),
			"angle_types"_a.none() = nb::none(), "dihedrals"_a.none() = nb::none(), "dihedral_types"_a.none() = nb::none(),
			"impropers"_a.none() = nb::none(), "improper_types"_a.none() = nb::none(), R"doc(
Build the topology of a system of ``n_particles`` particles.

Parameters
----------
n_particles : int
    The number of particles.
bonds, angles, dihedrals, impropers : array_like, optional
    Arrays of shape (M, 2), (M, 3), (M, 4) and (M, 4) with the row indices of the particles involved in each link.
bond_types, angle_types, dihedral_types, improper_types : sequence of str, optional
    The type name of each link. Links without types get type "1".
)doc")
		.def_prop_ro("n_particles", &Topology::n_particles, "The number of particles the topology refers to.")
		.def_prop_ro("molecule_ids", [](const Topology &t) {
				std::size_t shape[1] = { t.n_particles() };
				return nb::ndarray<nb::numpy, const int64_t>(t.molecule_ids().data(), 1, shape, nb::handle());
			}, nb::rv_policy::reference_internal, R"doc(
The molecule of each particle (a read-only array). Molecules are the connected components of the bond graph, numbered
in order of their lowest particle index. A particle without bonds is a molecule of its own.
)doc")
		.def_prop_ro("n_molecules", &Topology::n_molecules)
		.def("__repr__", [](const Topology &t) {
				return fmt::format("<Topology n_particles={}, bonds={}, angles={}, dihedrals={}, impropers={}>", t.n_particles(), t.bonds().size(),
						t.angles().size(), t.dihedrals().size(), t.impropers().size());
			});

	def_links<2>(topology, "bond", [](const Topology &t) -> const Bonds & { return t.bonds(); });
	def_links<3>(topology, "angle", [](const Topology &t) -> const Angles & { return t.angles(); });
	def_links<4>(topology, "dihedral", [](const Topology &t) -> const Dihedrals & { return t.dihedrals(); });
	def_links<4>(topology, "improper", [](const Topology &t) -> const Impropers & { return t.impropers(); });

	nb::class_<Builder>(m, "Builder", R"doc(
A mutable, particle-by-particle representation of a system, used to build and edit frames and topologies.

Call :meth:`build` to obtain a :class:`Frame` with its :class:`Topology` attached. Links refer to particles by row index.
)doc")
		.def(nb::init<const Box &>(), "box"_a = Box(), "An empty builder.")
		.def_static("from_frame", &Builder::from_frame, "frame"_a, R"doc(
A builder that contains a copy of the given frame: properties, per-frame data and topology. The type map is copied too,
so adding types to the builder does not change the frame's.
)doc")
		.def_prop_ro("N", &Builder::N, "The number of particles.")
		.def("__len__", &Builder::N)
		.def_prop_rw("box", [](const Builder &b) { return b.box(); }, &Builder::set_box)
		.def_prop_rw("time", &Builder::time, &Builder::set_time)
		.def_prop_rw("step", [](const Builder &b) { return b.step(); }, [](Builder &b, std::optional<int64_t> step) { b.set_step(step); },
				nb::for_setter(nb::arg("step").none()))
		.def_prop_ro("attributes", [](Builder &b) -> Attributes & { return b.attributes(); }, nb::rv_policy::reference_internal)
		.def_prop_ro("type_names", [](const Builder &b) { return b.type_map().names(); }, "The particle type names, sorted by id.")
		.def("add_particle", &Builder::add_particle, "type"_a, "position"_a, "id"_a.none() = nb::none(), R"doc(
Add a particle and return its row index. Properties other than positions, types and ids are set to zero. If no id is
given, the particle gets the largest id in use plus one.
)doc")
		.def("remove_particles", [](Builder &b, nb::handle selection) {
				b.remove_particles(to_indices(selection, b.N()));
			}, "selection"_a, R"doc(
Remove particles, given as row indices or as a boolean mask. The remaining particles keep their order and are
re-indexed contiguously; links that involve removed particles are removed.
)doc")
		.def("add_bond", &Builder::add_bond, "p"_a, "q"_a, "type"_a = Bonds::DEFAULT_TYPE, "Add a bond and return its index.")
		.def("add_angle", &Builder::add_angle, "p"_a, "q"_a, "r"_a, "type"_a = Angles::DEFAULT_TYPE, "Add an angle and return its index.")
		.def("add_dihedral", &Builder::add_dihedral, "p"_a, "q"_a, "r"_a, "s"_a, "type"_a = Dihedrals::DEFAULT_TYPE, "Add a dihedral and return its index.")
		.def("add_improper", &Builder::add_improper, "p"_a, "q"_a, "r"_a, "s"_a, "type"_a = Impropers::DEFAULT_TYPE, "Add an improper and return its index.")
		.def("build", &Builder::build, "Build a new frame (with its topology attached). The builder is left unchanged.")
		.def("__repr__", [](const Builder &b) {
				return fmt::format("<Builder N={}, bonds={}, angles={}, dihedrals={}, impropers={}>", b.N(), b.bonds().size(), b.angles().size(),
						b.dihedrals().size(), b.impropers().size());
			});
}

} // namespace ba::python
