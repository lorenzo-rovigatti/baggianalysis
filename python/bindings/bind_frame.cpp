/*
 * bind_frame.cpp
 *
 * TypeMap, Attributes and Frame (with its property table).
 */

#include "numpy_utils.h"

#include <baggianalysis/data/Frame.h>
#include <baggianalysis/data/Selection.h>
#include <baggianalysis/data/Topology.h>

#include <nanobind/operators.h>
#include <nanobind/stl/bind_map.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/shared_ptr.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/variant.h>
#include <nanobind/stl/vector.h>

#include <spdlog/fmt/fmt.h>

#include <list>

using namespace nb::literals;

namespace ba::python {

namespace {

/// A dict-like view of a frame's properties. It keeps the frame alive
struct PropertyTable {
	nb::object owner;
	Frame *frame;

	nb::object get(const std::string &name) const {
		if(!frame->has(name)) {
			throw nb::key_error(name.c_str());
		}
		return property_view(frame->property(name));
	}

	void remove(const std::string &name) {
		if(!frame->has(name)) {
			throw nb::key_error(name.c_str());
		}
		frame->remove_property(name);
	}
};

nb::object optional_view(Frame &frame, const std::string &name) {
	return frame.has(name) ? property_view(frame.property(name)) : nb::none();
}

void assign_or_remove(Frame &frame, const std::string &name, nb::handle value) {
	if(value.is_none()) {
		if(frame.has(name)) {
			frame.remove_property(name);
		}
	}
	else {
		assign_property(frame, name, value);
	}
}

int32_t type_id_or_key_error(const TypeMap &map, const std::string &name) {
	if(!map.contains(name)) {
		throw nb::key_error(("Unknown type '" + name + "'").c_str());
	}
	return map.id(name);
}

} // namespace

void bind_frame(nb::module_ &m) {
	nb::class_<TypeMap>(m, "TypeMap", R"doc(
Map between type names and integer type ids (the position of the name in the list).

Type maps are append-only: ids never change once assigned, so a single map can be shared by all the frames of a
trajectory.
)doc")
		.def(nb::init<>())
		.def(nb::init<const std::vector<std::string> &>(), "names"_a, "Build a map from a list of unique names.")
		.def("__len__", &TypeMap::size)
		.def("__contains__", &TypeMap::contains, "name"_a)
		.def("id", &type_id_or_key_error, "name"_a, "The id of the given type name. Raises KeyError if the name is unknown.")
		.def("add", &TypeMap::add, "name"_a, "Return the id of the given name, adding the name to the map if needed.")
		.def("name", &TypeMap::name, "id"_a, "The name of the type with the given id.")
		.def_prop_ro("names", &TypeMap::names, "The list of type names, sorted by id.")
		.def(nb::self == nb::self)
		.def("__repr__", [](const TypeMap &map) {
				std::string names;
				for(const auto &name : map.names()) {
					names += (names.empty() ? "'" : ", '") + name + "'";
				}
				return "TypeMap([" + names + "])";
			});

	nb::bind_map<Attributes>(m, "Attributes", "Per-frame metadata: a dict-like object mapping names to ints, floats or strings.");

	nb::class_<PropertyTable>(m, "PropertyTable", R"doc(
A dict-like view of the properties of a frame.

Getting a property returns a numpy view of its data: changes to the array change the frame. Setting a property follows
numpy's broadcasting rules: if the property exists and the value can be broadcast to its shape, the data are written in
place. Otherwise a new property is created, with a dtype inferred from the value (float64, int64 or int32), unless the
name is reserved (see :class:`Frame`).
)doc")
		.def("__getitem__", &PropertyTable::get, "name"_a)
		.def("__setitem__", [](PropertyTable &table, const std::string &name, nb::handle value) {
				assign_property(*table.frame, name, value);
			}, "name"_a, "value"_a)
		.def("__delitem__", &PropertyTable::remove, "name"_a)
		.def("__contains__", [](const PropertyTable &table, const std::string &name) {
				return table.frame->has(name);
			}, "name"_a)
		.def("__len__", [](const PropertyTable &table) {
				return table.frame->property_names().size();
			})
		.def("__iter__", [](const PropertyTable &table) {
				return nb::iter(nb::cast(table.frame->property_names()));
			})
		.def("keys", [](const PropertyTable &table) {
				return table.frame->property_names();
			}, "The property names, in alphabetical order.")
		.def("items", [](const PropertyTable &table) {
				nb::list items;
				for(const auto &name : table.frame->property_names()) {
					items.append(nb::make_tuple(name, table.get(name)));
				}
				return items;
			})
		.def("__repr__", [](const PropertyTable &table) {
				std::string names;
				for(const auto &name : table.frame->property_names()) {
					names += (names.empty() ? "'" : ", '") + name + "'";
				}
				return "PropertyTable([" + names + "])";
			});

	auto frame = nb::class_<Frame>(m, "Frame", R"doc(
A single configuration: a table of per-particle properties plus some per-frame data (box, time, step, attributes,
topology).

Every frame has ``positions`` (float64, shape (N, 3)), ``ids`` (int64, shape (N,)) and ``types`` (int32 ids into
:attr:`type_map`, shape (N,)). The other reserved properties are optional and have a fixed layout:

- ``velocities`` and ``angular_velocities``: float64, shape (N, 3)
- ``masses`` and ``charges``: float64, shape (N,)
- ``orientations``: float64, shape (N, 3, 3). ``orientations[i, k]`` is the k-th body axis of particle i in the lab
  frame (for oxDNA: a1, a2, a3), so a vector ``v`` in the body frame of particle i is ``v @ orientations[i]`` in the
  lab frame.

Any other property can be added through :attr:`properties`. Properties are returned as numpy views: changing the array
changes the frame, and a view stays valid even after the frame is gone.
)doc");

	frame
		.def(nb::init<std::size_t, std::shared_ptr<TypeMap>>(), "N"_a, "type_map"_a.none() = nb::none(), R"doc(
Create a frame with N particles, all at the origin, with ids 0, ..., N - 1 and type 0. If no type map is given, a new
one containing the single type "0" is created.
)doc")
		.def_prop_ro("N", &Frame::N, "The number of particles.")
		.def("__len__", &Frame::N)
		.def_prop_rw("box", [](const Frame &f) { return f.box(); }, &Frame::set_box)
		.def_prop_rw("time", &Frame::time, &Frame::set_time, "The physical time (float).")
		.def_prop_rw("step", [](const Frame &f) { return f.step(); }, [](Frame &f, std::optional<int64_t> step) { f.set_step(step); },
				nb::for_setter(nb::arg("step").none()), "The integer step, or None if the frame has none.")
		.def_prop_ro("attributes", [](Frame &f) -> Attributes & { return f.attributes(); }, nb::rv_policy::reference_internal,
				"Per-frame metadata (dict-like, modified in place).")
		.def_prop_rw("type_map", &Frame::type_map, &Frame::set_type_map, "The type map shared by the frames of a trajectory.")
		.def("type_id", [](const Frame &f, const std::string &name) { return type_id_or_key_error(*f.type_map(), name); }, "name"_a,
				"The id of the given type name.")
		.def_prop_rw("topology",
				[](const Frame &f) { return std::const_pointer_cast<Topology>(f.topology()); },
				[](Frame &f, std::shared_ptr<Topology> topology) { f.set_topology(topology); },
				nb::for_setter(nb::arg("topology").none()), "The topology (shared, immutable), or None.")
		.def_prop_ro("properties", [](nb::handle self) {
				return PropertyTable { nb::borrow(self), nb::cast<Frame *>(self) };
			}, "A dict-like view of all the properties.")
		.def("select", [](const Frame &f, std::optional<std::vector<std::string>> types) {
				Selection selection = types.has_value() ? select_types(f, *types) : select_all(f);
				return owning_array(std::move(selection), { selection.size() });
			}, "types"_a.none() = nb::none(), R"doc(
The indices of the particles that satisfy all the given criteria, as an int64 array. With no criteria, all particles
are selected.

Parameters
----------
types : list of str, optional
    Select the particles that have one of these types. Raises KeyError if a type is not in the type map.
)doc")
		.def("subset", [](const Frame &f, nb::handle selection) {
				return f.subset(to_indices(selection, f.N()));
			}, "selection"_a, R"doc(
A new frame that contains only the selected particles (given as indices or as a boolean mask), in the given order.
Properties and per-frame data are copied, the type map is shared and the topology (if any) keeps only the links
whose particles are all selected.
)doc")
		.def("copy", &Frame::copy, "A deep copy of the frame. The type map and the topology are shared.")
		.def("__copy__", &Frame::copy)
		.def("__deepcopy__", [](const Frame &f, nb::handle) { return f.copy(); }, "memo"_a)
		.def("__repr__", [](const Frame &f) {
				std::string names;
				for(const auto &name : f.property_names()) {
					names += (names.empty() ? "'" : ", '") + name + "'";
				}
				return fmt::format("<Frame N={}, time={}, properties=[{}]>", f.N(), f.time(), names);
			});

	// nanobind keeps pointers to docstrings, so the generated ones must outlive the module
	static std::list<std::string> docstrings;

	for(const char *name : { "positions", "ids", "types" }) {
		std::string property_name(name);
		docstrings.push_back("The '" + property_name + "' property (a numpy view). Assigning writes the values in place.");
		frame.def_prop_rw(name,
				[property_name](Frame &f) { return property_view(f.property(property_name)); },
				[property_name](Frame &f, nb::handle value) { assign_property(f, property_name, value); },
				docstrings.back().c_str());
	}

	for(const char *name : { "velocities", "angular_velocities", "masses", "charges", "orientations" }) {
		std::string property_name(name);
		docstrings.push_back("The '" + property_name + "' property (a numpy view), or None if the frame does not have it. Assigning None removes it.");
		frame.def_prop_rw(name,
				[property_name](Frame &f) { return optional_view(f, property_name); },
				[property_name](Frame &f, nb::handle value) { assign_or_remove(f, property_name, value); },
				nb::for_setter(nb::arg("value").none()),
				docstrings.back().c_str());
	}
}

} // namespace ba::python
