/*
 * module.cpp
 *
 * Entry point of the baggianalysis._core extension module.
 */

#include "bindings.h"

NB_MODULE(_core, m) {
	m.doc() = "The compiled core of baggianalysis. Use it through the baggianalysis package.";

	ba::python::bind_logger(m);
	ba::python::bind_box(m);
	ba::python::bind_frame(m);
	ba::python::bind_topology(m);
}
