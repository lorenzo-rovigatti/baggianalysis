/*
 * module.cpp
 *
 * Entry point of the baggianalysis._core extension module.
 */

#include "bindings.h"

#include <baggianalysis/defs.h>

NB_MODULE(_core, m) {
	m.doc() = "The compiled core of baggianalysis. Use it through the baggianalysis package.";

	// look-ups by name that fail become KeyErrors
	nb::register_exception_translator([](const std::exception_ptr &p, void *) {
		try {
			std::rethrow_exception(p);
		}
		catch(const ba::NotFoundError &e) {
			PyErr_SetString(PyExc_KeyError, e.what());
		}
	});

	ba::python::bind_logger(m);
	ba::python::bind_box(m);
	ba::python::bind_frame(m);
	ba::python::bind_topology(m);
	ba::python::bind_io(m);
	ba::python::bind_analysis(m);
}
